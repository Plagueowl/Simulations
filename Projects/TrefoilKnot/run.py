import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from gpu import *
import argparse
parser=argparse.ArgumentParser()
parser.add_argument('--grid',type=int,choices=(64,128,256),default=128)
parser.add_argument('--steps',type=int)
args=parser.parse_args()
n=args.grid
dt=.005*(128/n)**2
if args.steps is None: args.steps=round(15/dt)
if args.steps<1: parser.error('steps must be positive')
count=n**3
I=C.c_int
F=C.c_float
mod=gpu()
field=alloc(8*count)
image=alloc(4*n*n)
def step(name,*a):
    launch(mod,name,count,field,*a)
def fft(sign):
    for stride in (1,n,n*n):
        step('reorder',I(n),I(stride),I(n.bit_length()-1))
        span=2
        while span<=n:
            step('butterfly',I(n),I(stride),I(span),I(sign))
            span*=2
step('init',I(n))
frames=[]
capacity=16*n*n
counter=alloc(4)
edges=alloc(8*capacity)
records=['time,filament_components,ambiguous_cubes,crossed_faces']
def measure(k):
    call('cuMemsetD8_v2',counter,0,C.c_size_t(4))
    launch(mod,'connections',count,field,I(n),counter,edges,I(capacity))
    hits=int.from_bytes(read(counter,4),'little')
    if hits>capacity: raise RuntimeError(f'Increase edge capacity at step {k}: {hits} faces')
    graph={}
    for a,b in struct.iter_unpack('<ii',read(edges,hits*8)):
        graph.setdefault(a,[]).append(b)
        graph.setdefault(b,[]).append(a)
    ambiguous=sum(len(v)!=2 for v in graph.values())
    components=0
    while graph:
        stack=[next(iter(graph))]
        components+=1
        while stack: stack.extend(graph.pop(stack.pop(),[]))
    records.append(f'{k*dt:.3f},{components},{ambiguous},{hits}')
for k in range(args.steps+1):
    if k%round(.25/dt)==0 or k==args.steps:
        measure(k)
        launch(mod,'project',n*n,field,image,I(n))
        frames.append((n,n,read(image,4*n*n)))
    if k==args.steps: break
    step('localStep',I(count),F(dt/2))
    fft(-1)
    step('kinetic',I(n),F(dt))
    fft(1)
    step('localStep',I(count),F(dt/2))
movie(frames,'Trefoil vortex','Phase-winding crossings projected along z. Color encodes depth. Frames are spaced by 0.25 simulation time units except for a possible shorter final interval.')
Path('topology.csv').write_text('\n'.join(records))
print('Saved viewer.html and topology.csv')
