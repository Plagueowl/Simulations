import ctypes as C
import os, sys, subprocess, struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent
os.chdir(ROOT)
TOOLS = ROOT.parents[2] / "Tools"
cuda = C.WinDLL("nvcuda.dll")


def call(name, *args):
    err = getattr(cuda, name)(*args)
    if err:
        raise RuntimeError(f"{name}: CUDA error {err}")


def gpu():
    os.environ["PATH"] = str(TOOLS / "cuda/bin") + os.pathsep + os.environ["PATH"]

    call("cuInit", 0)
    ctx = C.c_void_p()
    call("cuCtxCreate_v2", C.byref(ctx), 0, 0)
    module = C.c_void_p()
    call(
        "cuModuleLoad", C.byref(module), os.fsencode(ROOT.parent / "build" / "kerr.ptx")
    )
    return module


def alloc(size):
    p = C.c_uint64()
    call("cuMemAlloc_v2", C.byref(p), C.c_size_t(size))
    return p


def launch(module, name, count, *values):
    fn = C.c_void_p()
    call("cuModuleGetFunction", C.byref(fn), module, name.encode())
    args = (C.c_void_p * len(values))(*(C.addressof(x) for x in values))
    call(
        "cuLaunchKernel", fn, (count + 127) // 128, 1, 1, 128, 1, 1, 0, None, args, None
    )


def read(p, n):
    buf = C.create_string_buffer(n)
    call("cuMemcpyDtoH_v2", buf, p, C.c_size_t(n))
    return buf.raw
