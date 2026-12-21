"""One TensorRT RTX engine per player. Retained across seeks by the Python interpreter."""

import ctypes as C
from pathlib import Path
import threading
import traceback
import os
import tempfile

_folder = Path(__file__).resolve().parent
_gpu = C.CDLL("libcuda.so.1")
_driver = C.CDLL(str(_folder / "motion.so"))
_lock = threading.Lock()
_inference = None


def _check(error):
    if error:
        raise RuntimeError(f"CUDA driver {error}")


class Network:
    def __init__(self):
        import tensorrt_rtx_bindings as trt

        _check(_gpu.cuInit(0))
        self.handle = C.c_void_p()
        _check(_gpu.cuDevicePrimaryCtxRetain(C.byref(self.handle), 0))
        _check(_gpu.cuCtxPushCurrent_v2(self.handle))
        try:
            self.logger = trt.Logger(trt.Logger.WARNING)
            self.runtime = trt.Runtime(self.logger)
            self.engine = self.runtime.deserialize_cuda_engine(
                (_folder / "rife.engine").read_bytes()
            )
            self.config = self.engine.create_runtime_config()
            self.cache = self.config.create_runtime_cache()
            cache_dir = (
                Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
                / "aki-player"
            )
            path = cache_dir / "rife-4.25-lite-1024-640-v1.trtcache"
            try:
                if path.is_file() and path.stat().st_size < 128 * 1024 * 1024:
                    self.cache.deserialize(path.read_bytes())
            except (OSError, RuntimeError, ValueError):
                pass
            self.config.set_runtime_cache(self.cache)
            self.context = self.engine.create_execution_context(self.config)
            if self.context and self.cache.has_unserialized_changes():
                try:
                    cache_dir.mkdir(exist_ok=True, parents=True, mode=0o700)
                    with tempfile.NamedTemporaryFile(dir=cache_dir, delete=False) as t:
                        t.write(bytes(self.cache.serialize()))
                    os.replace(t.name, path)
                except (OSError, RuntimeError):
                    pass
            if not self.context or tuple(self.engine.get_tensor_shape("input")) != (
                1,
                11,
                640,
                1024,
            ):
                raise RuntimeError("Incompatible RIFE engine")
        finally:
            _check(_gpu.cuCtxPopCurrent_v2(C.byref(self.handle)))


@C.CFUNCTYPE(C.c_int, C.c_void_p, C.c_void_p, C.c_void_p)
def _run(x, y, stream):
    try:
        ctx = _inference.context
        if not ctx.set_tensor_address("input", x) or not ctx.set_tensor_address(
            "motion", y
        ):
            return 0
        return int(ctx.execute_async_v3(stream))
    except Exception:
        traceback.print_exc()
        return 0


def enable():
    global _inference
    with _lock:
        if _inference is None:
            _inference = Network()
        _driver.aki_set_infer.argtypes = [C.c_void_p]
        _driver.aki_set_infer.restype = None
        _driver.aki_set_infer(_run)
