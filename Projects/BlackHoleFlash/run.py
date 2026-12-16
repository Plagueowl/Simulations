import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from gpu import *
import argparse, array, base64, csv, json, math, zlib

ap=argparse.ArgumentParser()
ap.add_argument('--spin',type=float,default=.7)
ap.add_argument('--inclination',type=float,default=65)
ap.add_argument('--grid',type=int,choices=(128,256,512),default=256)
ap.add_argument('--span',type=float,default=12,help='Half-width of camera screen in M')
ap.add_argument('--detector',type=int,nargs=2,metavar=('X','Y'))
a=ap.parse_args()
if abs(a.spin)>=1 or not 1<a.inclination<89 or a.span<=0: ap.error('Require |spin|<1, inclination between 1 and 89 degrees and positive span')
n=a.grid
if a.detector and any(v<0 or v>=n for v in a.detector): ap.error('detector outside image')
bins=100
mod=gpu()
I,D=C.c_int,C.c_double
spin,inc=D(a.spin),D(math.radians(a.inclination))
def zero(size):
    p=alloc(size)
    call('cuMemsetD8_v2',p,0,C.c_size_t(size))
    return p
def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data)&0xffffffff)
palette=bytes(c for j in range(256) for c in (j,int(190*(j/255)**2),int(255*(j/255)**4)))
def encode(data,width):
    pixels=bytes(min(255,int(255*math.log1p(1000*v)/math.log(1001))) for v in data)
    rows=b''.join(b'\0'+pixels[i:i+width] for i in range(0,len(pixels),width))
    png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,width,8,3,0,0,0))+chunk(b'PLTE',palette)+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b'')
    return 'data:image/png;base64,'+base64.b64encode(png).decode()
def capture(width,span,cx,cy,orders=C.c_uint64(),best=C.c_uint64()):
    p=zero(bins*width*width*4)
    try:
        launch(mod,'trace',width*width,p,orders,best,I(width),I(bins),spin,inc,D(span),D(cx),D(cy))
        for k in range(bins):
            yield array.array('f',read(C.c_uint64(p.value+k*width*width*4),width*width*4))
    finally:call('cuMemFree_v2',p)
orders,best=zero(16*bins),zero(32*bins)
frames=[]; rows=[]
for k,data in enumerate(capture(n,a.span,0.,0.,orders,best)):
    frames.append(encode(data,n))
    rows.append([90+k,sum(data)*(2*a.span/n)**2,max(data)])
weights=array.array('f',read(orders,16*bins))
winners=array.array('Q',read(best,32*bins))
if a.detector:
    # Reuse the exact screen ray independently for the optional linear detector.
    x,y=a.detector
    detector=[d[0] for d in capture(1,1.,a.span*(2*(x+.5)/n-1),a.span*(1-2*(y+.5)/n))]
else:detector=['']*bins
for k,row in enumerate(rows):row.extend([weights[j*bins+k]*(2*a.span/n)**2 for j in range(4)]+[detector[k]])
with open('lightcurve.csv','w',newline='') as out:
    writer=csv.writer(out);writer.writerow(['arrival_start_M','total_screen_weight','brightest_pixel','first_crossing','second','third','later','detector']);writer.writerows(rows)
def record(cx,cy,order,k):
    buf,count=alloc(4502*32),zero(4)
    launch(mod,'record',1,D(cx),D(cy),spin,inc,I(order),buf,count)
    size=struct.unpack('i',read(count,4))[0]
    pts=list(struct.iter_unpack('dddd',read(buf,size*32)))
    if size<2 or not 90+k<=pts[-1][3]<91+k:raise RuntimeError('Recorded arrival does not match camera bin')
    for ptr in [count,buf]:call('cuMemFree_v2',ptr)
    return pts
paths=[]
for order in range(3):
    k=max(range(bins),key=lambda t:weights[order*bins+t])
    win=winners[order*bins+k]
    if not win:continue
    pixel=win&0xffffffff
    cx=a.span*(2*(pixel%n+.5)/n-1)
    cy=a.span*(1-2*(pixel//n+.5)/n)
    pts=record(cx,cy,order,k)
    bundle=[]
    used={pixel}
    for other in sorted(range(bins),key=lambda t:-weights[order*bins+t]):
        candidate=winners[order*bins+other]
        if not candidate:continue
        idx=candidate&0xffffffff
        if idx in used or weights[order*bins+other]<weights[order*bins+k]*.005:continue
        ray=record(a.span*(2*(idx%n+.5)/n-1),a.span*(1-2*(idx//n+.5)/n),order,other)
        bundle.append([[round(c,6) for c in pt] for pt in ray])
        used.add(idx)
        if len(bundle)==3:break
    half=a.span/(4 if order==0 else 9)
    detail=[encode(data,145) for data in capture(145,half,cx,cy)]
    paths.append(dict(order=order,k=k,cx=cx,cy=cy,half=half,arrival=pts[-1][3],
                      bundle=bundle,points=[[round(c,6) for c in pt] for pt in pts],detail=detail))
    print('Crossing',order+1,'pixel',pixel%n,pixel//n,'arrival',round(pts[-1][3],3),'M')
payload=dict(frames=frames,paths=paths,span=a.span,n=n,spin=a.spin,inc=a.inclination)
page=Path('viewer.tpl').read_text(encoding='utf-8-sig').replace('FLASH_DATA',json.dumps(payload,separators=(',',':')))
Path('viewer.html').write_text(page,encoding='utf-8')
print('Saved viewer.html and lightcurve.csv')
