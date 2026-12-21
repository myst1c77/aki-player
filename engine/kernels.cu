// Device code compiled offline with NVRTC. Work in native YUV all the way to
// mpv. Only the motion estimator needs a smaller RGB view.
using u8 = unsigned char;
using u16 = unsigned short;
using u64 = unsigned long long;
struct Picture {
    u64 y, u, v;
    int w, h, bits;
};
__device__ float clamp(float x, float a, float b) {
    return fminf(b, fmaxf(a, x));
}
__device__ float mix(float a, float b, float t) {
    return a + t * (b - a);
}
__device__ u16 to16(float f) {
    u16 h;
    asm("cvt.rn.f16.f32 %0,%1;" : "=h"(h) : "f"(f));
    return h;
}
__device__ float from16(u16 h) {
    float f;
    asm("cvt.f32.f16 %0,%1;" : "=f"(f) : "h"(h));
    return f;
}
__device__ float read(u64 base, int n, int bits) {
    return bits == 8 ? float(((u8 *)base)[n]) : float(((u16 *)base)[n]);
}
__device__ void write(u64 base, int n, int bits, float value) {
    int v = __float2int_rn(clamp(value, 0.f, float((1 << bits) - 1)));
    if (bits == 8)
        ((u8 *)base)[n] = v;
    else
        ((u16 *)base)[n] = v;
}
__device__ float sample(u64 base, int w, int h, int bits, float x, float y) {
    x = clamp(x, 0, w - 1);
    y = clamp(y, 0, h - 1);
    int ix = x, iy = y, a = iy * w + ix, b = a + (ix < w - 1), c = a + (iy < h - 1 ? w : 0),
        d = c + b - a;
    return mix(mix(read(base, a, bits), read(base, b, bits), x - ix),
               mix(read(base, c, bits), read(base, d, bits), x - ix), y - iy);
}
__device__ float3 rgb(Picture p, float x, float y, int full) {
    float scale = 1.f / (1 << (p.bits - 8));
    float l = sample(p.y, p.w, p.h, p.bits, x, y) * scale;
    float u = sample(p.u, p.w / 2, p.h / 2, p.bits, x * .5f - .25f, y * .5f - .25f) * scale - 128;
    float v = sample(p.v, p.w / 2, p.h / 2, p.bits, x * .5f - .25f, y * .5f - .25f) * scale - 128;
    l = full ? l / 255.f : (l - 16) / 219.f;
    float m = full ? 1 / 255.f : 1 / 224.f;
    u *= m;
    v *= m;
    return make_float3(clamp(l + 1.5748f * v, 0, 1), clamp(l - .187324f * u - .468124f * v, 0, 1),
                       clamp(l + 1.8556f * u, 0, 1));
}
extern "C" __global__ void prepare(Picture a, Picture b, u16 *input, float t, int w, int h, int full) {
    int i = blockDim.x * blockIdx.x + threadIdx.x, j = blockDim.y * blockIdx.y + threadIdx.y;
    if (i >= w || j >= h)
        return;
    int n = w * h, k = i + w * j;
    float x = (i + .5f) * a.w / w - .5f, y = (j + .5f) * a.h / h - .5f;
    float3 c = rgb(a, x, y, full), d = rgb(b, x, y, full);
    input[k] = to16(c.x);
    input[k + n] = to16(c.y);
    input[k + 2 * n] = to16(c.z);
    input[k + 3 * n] = to16(d.x);
    input[k + 4 * n] = to16(d.y);
    input[k + 5 * n] = to16(d.z);
    input[k + 6 * n] = to16(t);
    input[k + 7 * n] = to16(i * 2.f / (w - 1) - 1.f);
    input[k + 8 * n] = to16(j * 2.f / (h - 1) - 1.f);
    input[k + 9 * n] = to16(2.f / (w - 1));
    input[k + 10 * n] = to16(2.f / (h - 1));
}
__device__ float f16sample(const u16 *p, int w, int h, float x, float y) {
    x = clamp(x, 0, w - 1);
    y = clamp(y, 0, h - 1);
    int ix = x, iy = y, a = iy * w + ix, b = a + (ix < w - 1), c = a + (iy < h - 1 ? w : 0),
        d = c + b - a;
    return mix(mix(from16(p[a]), from16(p[b]), x - ix), mix(from16(p[c]), from16(p[d]), x - ix), y - iy);
}
__device__ void compose(Picture a, Picture b, Picture o, int x, int y, float ax, float ay, float bx,
                        float by, float m) {
    float la = sample(a.y, a.w, a.h, a.bits, x + ax, y + ay);
    float lb = sample(b.y, b.w, b.h, b.bits, x + bx, y + by);
    write(o.y, y * a.w + x, a.bits, mix(lb, la, m));
    if ((x | y) & 1)
        return;
    int w = a.w >> 1, h = a.h >> 1, k = (y >> 1) * w + (x >> 1);
    float xa = (x + ax) * .5f, ya = (y + ay) * .5f, xb = (x + bx) * .5f, yb = (y + by) * .5f;
    write(o.u, k, a.bits, mix(sample(b.u, w, h, a.bits, xb, yb), sample(a.u, w, h, a.bits, xa, ya), m));
    write(o.v, k, a.bits, mix(sample(b.v, w, h, a.bits, xb, yb), sample(a.v, w, h, a.bits, xa, ya), m));
}
extern "C" __global__ void neural(Picture a, Picture b, Picture o, const u16 *flow, int w, int h) {
    int x = blockDim.x * blockIdx.x + threadIdx.x, y = blockDim.y * blockIdx.y + threadIdx.y;
    if (x >= a.w || y >= a.h)
        return;
    float u = (x + .5f) * w / a.w - .5f, v = (y + .5f) * h / a.h - .5f;
    float sx = float(a.w) / w, sy = float(a.h) / h;
    float ax = f16sample(flow, w, h, u, v) * sx;
    float ay = f16sample(flow + w * h, w, h, u, v) * sy;
    float bx = f16sample(flow + 2 * w * h, w, h, u, v) * sx;
    float by = f16sample(flow + 3 * w * h, w, h, u, v) * sy;
    float m = f16sample(flow + 4 * w * h, w, h, u, v);
    compose(a, b, o, x, y, ax, ay, bx, by, m);
}
extern "C" __global__ void luma(Picture p, u8 *dst, int pitch) {
    int x = blockDim.x * blockIdx.x + threadIdx.x, y = blockDim.y * blockIdx.y + threadIdx.y;
    if (x < p.w && y < p.h)
        dst[y * pitch + x] = int(read(p.y, y * p.w + x, p.bits)) >> (p.bits - 8);
}
__device__ float2 flowAt(const short2 *src, int pitch, int w, int h, float x, float y) {
    x = clamp((x - .5f) * .5f, 0, w - 1);
    y = clamp((y - .5f) * .5f, 0, h - 1);
    int i = x, j = y, a = j * pitch + i, b = a + (i < w - 1), c = a + (j < h - 1 ? pitch : 0),
        d = c + b - a;
    short2 v0 = src[a], v1 = src[b], v2 = src[c], v3 = src[d];
    return make_float2(mix(mix(v0.x, v1.x, x - i), mix(v2.x, v3.x, x - i), y - j) / 32.f,
                       mix(mix(v0.y, v1.y, x - i), mix(v2.y, v3.y, x - i), y - j) / 32.f);
}
__device__ float confidence(float2 v, float2 back) {
    float x = v.x + back.x, y = v.y + back.y;
    return 1.f / (1.f + (x * x + y * y) / (1.f + .006f * (v.x * v.x + v.y * v.y)));
}
extern "C" __global__ void optical(Picture a, Picture b, Picture o, const short2 *fw, const short2 *bw,
                                   int pitch, float t) {
    int x = blockDim.x * blockIdx.x + threadIdx.x, y = blockDim.y * blockIdx.y + threadIdx.y;
    if (x >= a.w || y >= a.h)
        return;
    int w = a.w / 2, h = a.h / 2;
    float2 f = flowAt(fw, pitch, w, h, x, y), r = flowAt(bw, pitch, w, h, x, y);
    // Inverse-warp each direction, then choose the more consistent estimate at occlusions.
    for (int k = 0; k < 2; k++) {
        f = flowAt(fw, pitch, w, h, x - t * f.x, y - t * f.y);
        r = flowAt(bw, pitch, w, h, x - (1 - t) * r.x, y - (1 - t) * r.y);
    }
    float ca = confidence(f, flowAt(bw, pitch, w, h, x + (1 - t) * f.x, y + (1 - t) * f.y));
    float cb = confidence(r, flowAt(fw, pitch, w, h, x + t * r.x, y + t * r.y));
    float wa = (1 - t) * (.03f + ca), wb = t * (.03f + cb);
    float m = wa / (wa + wb);
    if (ca + cb < .15f)
        m = t < .5f ? 1.f : 0.f;
    compose(a, b, o, x, y, -t * f.x, -t * f.y, -(1 - t) * r.x, -(1 - t) * r.y, m);
}
