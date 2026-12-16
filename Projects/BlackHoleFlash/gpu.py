import ctypes as C
import os, sys, subprocess, struct
from pathlib import Path
ROOT=Path(__file__).resolve().parent
os.chdir(ROOT)
cuda=C.WinDLL('nvcuda.dll')
def call(name,*args):
    err=getattr(cuda,name)(*args)
    if err: raise RuntimeError(f'{name}: CUDA error {err}')


def compile_model():
    tools = Path(os.environ.get("SIMULATION_TOOLS") or Path(sys.executable).parent.parent)
    helper = tools / "compile-nvrtc.py"
    if helper.is_file():
        env = os.environ.copy()
        env["PATH"] = str(tools / "cuda/bin") + os.pathsep + env.get("PATH", "")
        subprocess.run([sys.executable, str(helper), "model.cu", "model.ptx"], env=env, check=True)
    else:
        for parent in ROOT.parents:
            helper = parent / "CompileCuda.py"
            if helper.is_file():
                subprocess.run([sys.executable, str(helper), "model.cu", "model.ptx"], check=True)
                return
        raise RuntimeError("Set SIMULATION_TOOLS to your Tools folder or keep the project in the repo.")


def gpu():
    compile_model()
    call('cuInit',0)
    ctx=C.c_void_p()
    call('cuCtxCreate_v2',C.byref(ctx),0,0)
    module=C.c_void_p()
    call('cuModuleLoad',C.byref(module),b'model.ptx')
    return module
def alloc(size):
    p=C.c_uint64()
    call('cuMemAlloc_v2',C.byref(p),C.c_size_t(size))
    return p
def launch(module,name,count,*values):
    fn=C.c_void_p()
    call('cuModuleGetFunction',C.byref(fn),module,name.encode())
    args=(C.c_void_p*len(values))(*(C.addressof(x) for x in values))
    call('cuLaunchKernel',fn,(count+127)//128,1,1,128,1,1,0,None,args,None)
def read(p,n):
    buf=C.create_string_buffer(n)
    call('cuMemcpyDtoH_v2',buf,p,C.c_size_t(n))
    return buf.raw
def movie(frames,heading,caption):
    import base64
    images=[]
    for w,h,data in frames:
        bmp=struct.pack('<2sIHHI',b'BM',54+len(data),0,0,54)+struct.pack('<IiiHHIIiiII',40,w,-h,1,32,0,len(data),0,0,0,0)+data
        images.append('data:image/bmp;base64,'+base64.b64encode(bmp).decode())
    import json
    Path('viewer.html').write_text(f'<meta charset=utf-8><title>{heading}</title><style>body{{background:#101820;color:#e5eff2;font:18px system-ui;max-width:850px;margin:3vh auto}}img{{width:100%;height:65vh;object-fit:contain;background:black}}input{{width:65%}}</style><h1>{heading}</h1><p>{caption}</p><img id="scene"><p><button id="play">Pause</button> <input id="slider" type="range" min="0" max="{len(images)-1}" value="0"> <output id="label"></output><script>const frames={json.dumps(images)};let running=true;function show(i){{scene.src=frames[i];slider.value=i;label.value=i+" / "+slider.max}}slider.oninput=()=>{{running=false;play.textContent="Play";show(+slider.value)}};play.onclick=()=>{{running=!running;play.textContent=running?"Pause":"Play"}};show(0);setInterval(()=>{{if(running)show((+slider.value+1)%frames.length)}},160)</script>',encoding='utf-8')
