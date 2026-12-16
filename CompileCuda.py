"""Build a GPU shader with the CUDA Toolkit installed on this PC."""

import ctypes as c
import os
from pathlib import Path
import sys


def check(code, operation):
    if code:
        raise RuntimeError(f"{operation} failed with NVRTC code {code}")


def compile_shader(source, target):
    cuda_path = os.environ.get("CUDA_PATH")
    if not cuda_path:
        raise RuntimeError("Set CUDA_PATH to your CUDA Toolkit folder.")
    toolkit = Path(cuda_path)
    binaries = toolkit / "bin"
    os.environ["PATH"] = str(binaries) + os.pathsep + os.environ.get("PATH", "")
    with os.add_dll_directory(str(binaries)):
        compiler = c.CDLL(str(binaries / "nvrtc64_120_0.dll"))
        program = c.c_void_p()
        check(compiler.nvrtcCreateProgram(c.byref(program), source.read_bytes(),
                                          source.name.encode(), 0, None, None), "Read shader")
        try:
            options = [b"-std=c++17", b"-arch=compute_75",
                       f"-I{source.parent}".encode(), f"-I{toolkit / 'include'}".encode()]
            args = (c.c_char_p * len(options))(*options)
            status = compiler.nvrtcCompileProgram(program, len(options), args)
            size = c.c_size_t()
            if status:
                check(compiler.nvrtcGetProgramLogSize(program, c.byref(size)), "Read log size")
                log = c.create_string_buffer(size.value)
                check(compiler.nvrtcGetProgramLog(program, log), "Read log")
                raise RuntimeError(log.value.decode(errors="replace") or f"NVRTC code {status}")
            check(compiler.nvrtcGetPTXSize(program, c.byref(size)), "Read shader size")
            ptx = c.create_string_buffer(size.value)
            check(compiler.nvrtcGetPTX(program, ptx), "Read compiled shader")
            target.write_bytes(ptx.value)
        finally:
            compiler.nvrtcDestroyProgram(c.byref(program))


if __name__ == "__main__":
    compile_shader(*(Path(name).resolve() for name in sys.argv[1:]))
