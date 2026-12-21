"""Compile CUDA source using NVIDIA NVRTC 12 from a local wheel."""

import ctypes as c
from pathlib import Path
import sys

a = c.CDLL(sys.argv[1])
src = Path(sys.argv[2])
prog = c.c_void_p()
assert (
    a.nvrtcCreateProgram(
        c.byref(prog), src.read_bytes(), src.name.encode(), 0, None, None
    )
    == 0
)
opts = (c.c_char_p * 3)(
    b"--std=c++17", b"--gpu-architecture=compute_75", b"--use_fast_math"
)
status = a.nvrtcCompileProgram(prog, len(opts), opts)
sz = c.c_size_t()
a.nvrtcGetProgramLogSize(prog, c.byref(sz))
buf = c.create_string_buffer(sz.value)
a.nvrtcGetProgramLog(prog, buf)
print(buf.value.decode())
if status:
    raise SystemExit(status)
assert a.nvrtcGetPTXSize(prog, c.byref(sz)) == 0
buf = c.create_string_buffer(sz.value)
assert a.nvrtcGetPTX(prog, buf) == 0
src.with_suffix(".ptx").write_bytes(buf.value)
a.nvrtcDestroyProgram(c.byref(prog))
