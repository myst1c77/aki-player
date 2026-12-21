#include "nvOpticalFlowCuda.h"
#include <VapourSynth4.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

using Infer = int (*)(void *, void *, void *);
static atomic<Infer> infer{nullptr};
static atomic<int64_t> counters[6]{}; // output, generated, cuts, GPU microseconds, errors, mode
extern "C" void aki_set_infer(Infer f) {
    infer.store(f);
}
extern "C" void aki_stats(int64_t *out) {
    for (int i = 0; i < 6; i++)
        out[i] = counters[i].load();
}
static void check(CUresult r) {
    if (r != CUDA_SUCCESS) {
        const char *why = nullptr;
        cuGetErrorString(r, &why);
        throw runtime_error(string("CUDA: ") + (why ? why : to_string(int(r))));
    }
}
static void ofcheck(NV_OF_STATUS s, const char *operation) {
    if (s != NV_OF_SUCCESS)
        throw runtime_error(string("NVOF ") + operation + " (" + to_string(int(s)) + ")");
}
struct ScopedCtx {
    ScopedCtx(CUcontext c) { check(cuCtxPushCurrent(c)); }
    ~ScopedCtx() {
        CUcontext old;
        cuCtxPopCurrent(&old);
    }
};
struct Picture {
    CUdeviceptr y = 0, u = 0, v = 0;
    int w, h, bits;
};
struct OFBuffer {
    NvOFGPUBufferHandle handle = nullptr;
    CUdeviceptr ptr = 0;
    int pitch = 0;
};
struct Gpu {
    CUdevice dev{};
    CUcontext context = nullptr;
    CUmodule mod = nullptr;
    CUstream stream = nullptr;
    CUfunction prepare{}, warp{}, luminance{}, flow{};
    NV_OF_CUDA_API_FUNCTION_LIST api{};
    NvOFHandle of = nullptr;
    OFBuffer luma[2], vectors[2];
    Picture src[2]{}, dst{};
    CUdeviceptr data{}, result{};
    int w = 0, h = 0, bits = 8, last = -1, step = 1;
    bool useAI = false;
    static constexpr int nw = 1024, nh = 640;
    vector<CUdeviceptr> memory;
    CUdeviceptr allocate(size_t n) {
        CUdeviceptr p;
        check(cuMemAlloc(&p, n));
        memory.push_back(p);
        return p;
    }
    Picture create() {
        size_t n = size_t(w) * h * step;
        CUdeviceptr base = allocate(n + n / 2);
        return {base, base + n, base + n + n / 4, w, h, bits};
    }
    void makeBuffer(OFBuffer &b, bool in) {
        NV_OF_BUFFER_DESCRIPTOR d{};
        d.width = in ? w : w / 2;
        d.height = in ? h : h / 2;
        d.bufferUsage = in ? NV_OF_BUFFER_USAGE_INPUT : NV_OF_BUFFER_USAGE_OUTPUT;
        d.bufferFormat = in ? NV_OF_BUFFER_FORMAT_GRAYSCALE8 : NV_OF_BUFFER_FORMAT_SHORT2;
        ofcheck(api.nvOFCreateGPUBufferCuda(of, &d, NV_OF_CUDA_BUFFER_TYPE_CUDEVICEPTR, &b.handle),
                "create buffer");
        b.ptr = api.nvOFGPUBufferGetCUdeviceptr(b.handle);
        NV_OF_CUDA_BUFFER_STRIDE_INFO si{};
        ofcheck(api.nvOFGPUBufferGetStrideInfo(b.handle, &si), "buffer layout");
        b.pitch = si.strideInfo[0].strideXInBytes;
    }
    void init(int width, int height, int depth, bool neural, const char *path) {
        w = width;
        h = height;
        bits = depth;
        step = depth > 8 ? 2 : 1;
        useAI = neural;
        check(cuInit(0));
        check(cuDeviceGet(&dev, 0));
        check(cuDevicePrimaryCtxRetain(&context, dev));
        ScopedCtx scope(context);
        check(cuStreamCreate(&stream, CU_STREAM_NON_BLOCKING));
        check(cuModuleLoad(&mod, path));
        src[0] = create();
        src[1] = create();
        dst = create();
        if (useAI) {
            if (!infer.load())
                throw runtime_error("RIFE callback unavailable");
            check(cuModuleGetFunction(&prepare, mod, "prepare"));
            check(cuModuleGetFunction(&warp, mod, "neural"));
            data = allocate(nw * nh * 11 * 2);
            result = allocate(nw * nh * 5 * 2);
        } else {
            check(cuModuleGetFunction(&luminance, mod, "luma"));
            check(cuModuleGetFunction(&flow, mod, "optical"));
            ofcheck(NvOFAPICreateInstanceCuda(NV_OF_API_VERSION, &api), "create API");
            ofcheck(api.nvCreateOpticalFlowCuda(context, &of), "create device");
            ofcheck(api.nvOFSetIOCudaStreams(of, stream, stream), "bind streams");
            NV_OF_INIT_PARAMS init{};
            init.width = w;
            init.height = h;
            init.mode = NV_OF_MODE_OPTICALFLOW;
            init.perfLevel = NV_OF_PERF_LEVEL_MEDIUM;
            init.outGridSize = NV_OF_OUTPUT_VECTOR_GRID_SIZE_2;
            ofcheck(api.nvOFInit(of, &init), "init");
            for (auto &b : luma)
                makeBuffer(b, true);
            for (auto &b : vectors)
                makeBuffer(b, false);
        }
        counters[5] = neural ? 2 : 1;
    }
    ~Gpu() {
        if (!context)
            return;
        if (cuCtxPushCurrent(context) == CUDA_SUCCESS) {
            if (stream)
                cuStreamSynchronize(stream);
            if (of) {
                for (auto &b : luma)
                    if (b.handle)
                        api.nvOFDestroyGPUBufferCuda(b.handle);
                for (auto &b : vectors)
                    if (b.handle)
                        api.nvOFDestroyGPUBufferCuda(b.handle);
                api.nvOFDestroy(of);
            }
            for (auto p : memory)
                cuMemFree(p);
            if (mod)
                cuModuleUnload(mod);
            if (stream)
                cuStreamDestroy(stream);
            CUcontext old;
            cuCtxPopCurrent(&old);
        }
        cuDevicePrimaryCtxRelease(dev);
    }
    template <class... Ts> void launch(CUfunction fn, int width, int height, Ts... args) {
        void *a[] = {&args...};
        check(
            cuLaunchKernel(fn, (width + 31) / 32, (height + 7) / 8, 1, 32, 8, 1, 0, stream, a, nullptr));
    }
    void copy(const VSAPI *v, const VSFrame *in, VSFrame *out, Picture &p) {
        const VSFrame *frame = in ? in : out;
        for (int i = 0; i < 3; i++) {
            int width = (i ? w / 2 : w) * step;
            CUdeviceptr device = i == 0 ? p.y : i == 1 ? p.u : p.v;
            CUDA_MEMCPY2D c{};
            c.WidthInBytes = width;
            c.Height = (i ? h / 2 : h);
            if (in) {
                c.srcMemoryType = CU_MEMORYTYPE_HOST;
                c.srcHost = v->getReadPtr(frame, i);
                c.srcPitch = v->getStride(frame, i);
                c.dstMemoryType = CU_MEMORYTYPE_DEVICE;
                c.dstDevice = device;
                c.dstPitch = width;
            } else {
                c.dstMemoryType = CU_MEMORYTYPE_HOST;
                c.dstHost = v->getWritePtr(out, i);
                c.dstPitch = v->getStride(out, i);
                c.srcMemoryType = CU_MEMORYTYPE_DEVICE;
                c.srcDevice = device;
                c.srcPitch = width;
            }
            check(cuMemcpy2DAsync(&c, stream));
        }
    }
    void generate(int index, const VSAPI *v, const VSFrame *a, const VSFrame *b, VSFrame *out, float t,
                  int full) {
        ScopedCtx scope(context);
        if (index != last) {
            int start = 0;
            if (index == last + 1 && last >= 0) {
                swap(src[0], src[1]);
                swap(luma[0], luma[1]);
                start = 1;
            }
            for (int i = start; i < 2; ++i) {
                copy(v, i ? b : a, nullptr, src[i]);
                if (!useAI)
                    launch(luminance, w, h, src[i], luma[i].ptr, luma[i].pitch);
            }
            if (!useAI)
                for (int i = 0; i < 2; i++) {
                    NV_OF_EXECUTE_INPUT_PARAMS in{};
                    NV_OF_EXECUTE_OUTPUT_PARAMS op{};
                    in.inputFrame = luma[i].handle;
                    in.referenceFrame = luma[i ^ 1].handle;
                    in.disableTemporalHints = NV_OF_TRUE;
                    op.outputBuffer = vectors[i].handle;
                    ofcheck(api.nvOFExecute(of, &in, &op), "flow");
                }
            last = index;
        }
        if (useAI) {
            launch(prepare, nw, nh, src[0], src[1], data, t, nw, nh, full);
            if (!infer.load()((void *)data, (void *)result, (void *)stream))
                throw runtime_error("TensorRT RTX inference failed");
            launch(warp, w, h, src[0], src[1], dst, result, nw, nh);
        } else {
            launch(flow, w, h, src[0], src[1], dst, vectors[0].ptr, vectors[1].ptr, vectors[0].pitch / 4,
                   t);
        }
        copy(v, nullptr, out, dst);
        check(cuStreamSynchronize(stream));
    }
};

struct FrameOwner {
    const VSAPI *v;
    const VSFrame *p;
    ~FrameOwner() {
        if (p)
            v->freeFrame(p);
    }
};
struct Filter {
    const VSAPI *v = nullptr;
    VSNode *input = nullptr;
    VSVideoInfo vi{};
    int64_t num = 0, den = 0;
    int frames = 0;
    Gpu gpu;
    mutex guard;
    int prevIdx = -1, classification = 0;
    ~Filter() {
        if (input)
            v->freeNode(input);
    }
    // Quiet pairs are exact copies. A change in luminance and distribution
    // indicates a cut. Keep the previous exposure until the next original.
    int classify(const VSFrame *a, const VSFrame *b) {
        const int depth = vi.format.bitsPerSample;
        const int w = vi.width, h = vi.height;
        int hist[32] = {}, total = 0, diff = 0, major = 0;
        const int dy = max(1, h / 54), dx = max(1, w / 96);
        const uint8_t *pa = v->getReadPtr(a, 0), *pb = v->getReadPtr(b, 0);
        const int sa = v->getStride(a, 0), sb = v->getStride(b, 0);
        for (int y = dy / 2; y < h; y += dy) {
            const auto rowA = pa + sa * y, rowB = pb + sb * y;
            for (int x = dx / 2; x < w; x += dx) {
                int aa = depth == 8 ? rowA[x] : ((const uint16_t *)rowA)[x] >> (depth - 8);
                int bb = depth == 8 ? rowB[x] : ((const uint16_t *)rowB)[x] >> (depth - 8);
                ++hist[aa / 8];
                --hist[bb / 8];
                int d = abs(aa - bb);
                diff += d;
                major += d > 24;
                ++total;
            }
        }
        int change = 0;
        for (int bucket : hist)
            change += abs(bucket);
        if (diff == 0) {
            bool same = true;
            for (int i = 0; i < 3 && same; i++) {
                auto l = v->getReadPtr(a, i), r = v->getReadPtr(b, i);
                if (l == r)
                    continue;
                int bytes = v->getFrameWidth(a, i) * vi.format.bytesPerSample;
                for (int y = 0; y < v->getFrameHeight(a, i); y++) {
                    if (memcmp(l + v->getStride(a, i) * y, r + v->getStride(b, i) * y, bytes) != 0) {
                        same = false;
                        break;
                    }
                }
            }
            if (same)
                return 1;
        }
        if (diff > total * 53 || (change > total * .63 && diff > total * 19) ||
            (major > total * .46 && change > total * .31 && diff > total * 30))
            return 2;
        return 0;
    }
    double duration(const VSFrame *p) {
        auto props = v->getFramePropertiesRO(p);
        int err = 0;
        auto d = v->mapGetInt(props, "_DurationDen", 0, &err);
        auto n = v->mapGetInt(props, "_DurationNum", 0, &err);
        return (n > 0 && d > 0) ? double(n) / d : double(den) / num;
    }
    const VSFrame *get(int n, int reason, VSFrameContext *ctx, VSCore *core) {
        // Use exact rational source times, including 24000/1001. Durations
        // integrate over the overlap of source frames, for variable-rate MKV.
        int64_t divisor = den * vi.fpsNum;
        int64_t pos = int64_t(n) * num;
        int left = int(pos / divisor), right = min(frames - 1, left + 1);
        int64_t fraction = pos % divisor;
        if (reason == arInitial) {
            v->requestFrameFilter(left, input, ctx);
            if (right != left && fraction)
                v->requestFrameFilter(right, input, ctx);
            return nullptr;
        }
        if (reason != arAllFramesReady)
            return nullptr;
        FrameOwner a{v, v->getFrameFilter(left, input, ctx)};
        FrameOwner b{v, right == left || !fraction ? nullptr : v->getFrameFilter(right, input, ctx)};
        if (!a.p || (fraction && left != right && !b.p))
            throw runtime_error("Missing input frame");
        auto start = chrono::steady_clock::now();
        lock_guard lock(guard);
        if (fraction && b.p && prevIdx != left) {
            prevIdx = left;
            classification = classify(a.p, b.p);
        }
        float t = double(fraction) / divisor;
        int64_t inFirst = min(num, divisor - fraction);
        double dur = (inFirst * duration(a.p) + (num - inFirst) * duration(b.p ? b.p : a.p)) / divisor;
        VSFrame *frame = nullptr;
        if (!fraction || !b.p || classification != 0) {
            frame = v->copyFrame(a.p, core);
            if (fraction && b.p && classification == 2)
                counters[2]++;
        } else {
            int err = 0;
            int range = v->mapGetInt(v->getFramePropertiesRO(a.p), "_ColorRange", 0, &err);
            frame = v->newVideoFrame(&vi.format, vi.width, vi.height, a.p, core);
            try {
                gpu.generate(left, v, a.p, b.p, frame, t, !err && range == 0);
            } catch (...) {
                v->freeFrame(frame);
                throw;
            }
            counters[1]++;
        }
        auto props = v->getFramePropertiesRW(frame);
        v->mapSetInt(props, "_DurationNum", max<int64_t>(1, llround(dur * 1e9)), maReplace);
        v->mapSetInt(props, "_DurationDen", 1000000000, maReplace);
        counters[0]++;
        counters[3] +=
            chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - start).count();
        return frame;
    }
};
static const VSFrame *VS_CC getFrame(int n, int reason, void *data, void **, VSFrameContext *ctx,
                                     VSCore *core, const VSAPI *v) {
    try {
        return static_cast<Filter *>(data)->get(n, reason, ctx, core);
    } catch (const exception &e) {
        counters[4]++;
        v->setFilterError(e.what(), ctx);
        return nullptr;
    }
}
static void VS_CC destroyFilter(void *data, VSCore *, const VSAPI *) {
    delete static_cast<Filter *>(data);
}
static void VS_CC createFilter(const VSMap *in, VSMap *out, void *, VSCore *core, const VSAPI *v) {
    try {
        auto f = make_unique<Filter>();
        f->v = v;
        f->input = v->mapGetNode(in, "clip", 0, nullptr);
        f->vi = *v->getVideoInfo(f->input);
        auto &vi = f->vi;
        f->frames = vi.numFrames;
        auto target = v->mapGetInt(in, "fps", 0, nullptr);
        int err = 0;
        f->num = v->mapGetInt(in, "snum", 0, &err);
        if (err)
            f->num = vi.fpsNum;
        f->den = v->mapGetInt(in, "sden", 0, &err);
        if (err)
            f->den = vi.fpsDen;
        if (target < 1 || target > 240 || f->num <= 0 || f->den <= 0 || f->den > 1000000 ||
            f->num > target * f->den)
            throw runtime_error("Invalid source or target FPS");
        if (vi.width <= 0 || vi.height <= 0 || vi.format.colorFamily != cfYUV ||
            vi.format.sampleType != stInteger || vi.format.subSamplingW != 1 ||
            vi.format.subSamplingH != 1)
            throw runtime_error("Expected fixed size planar YUV 4:2:0");
        vi.numFrames =
            int(min<int64_t>(0x7ffffff0LL, (vi.numFrames * target * f->den + f->num - 1) / f->num));
        vi.fpsNum = target;
        vi.fpsDen = 1;
        bool ai = v->mapGetInt(in, "neural", 0, nullptr) != 0;
        f->gpu.init(vi.width, vi.height, vi.format.bitsPerSample, ai,
                    v->mapGetData(in, "ptx", 0, nullptr));
        VSFilterDependency deps[] = {{f->input, rpGeneral}};
        v->createVideoFilter(out, "AkiMotion", &vi, getFrame, destroyFilter, fmParallelRequests, deps, 1,
                             f.release(), core);
    } catch (const exception &e) {
        counters[4]++;
        v->mapSetError(out, e.what());
    }
}
VS_EXTERNAL_API(void) VapourSynthPluginInit2(VSPlugin *p, const VSPLUGINAPI *v) {
    v->configPlugin("app.akiplayer.motion", "aki", "Aki Motion", VS_MAKE_VERSION(1, 0),
                    VAPOURSYNTH_API_VERSION, 0, p);
    v->registerFunction("Motion", "clip:vnode;fps:int;neural:int;ptx:data;snum:int:opt;sden:int:opt;",
                        "clip:vnode;", createFilter, nullptr, p);
}
