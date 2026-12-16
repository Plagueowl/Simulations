using Z=float2;
__device__ Z mul(Z a,Z b){return {a.x*b.x-a.y*b.y,a.x*b.y+a.y*b.x};}
__device__ Z phase(float a){return {cosf(a),sinf(a)};}
extern "C" __global__ void init(Z* p,int n){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n*n)return;
 float a[3];int j=i;
 for(int k=0;k<3;k++){a[k]=2.7f*tanf(3.14159265f*((j%n+.5f)/n-.5f));j/=n;}
 float r=a[0]*a[0]+a[1]*a[1]+a[2]*a[2],q=1/(1+r);
 Z u={2*a[0]*q,2*a[1]*q},v={2*a[2]*q,(r-1)*q};
 Z u2=mul(u,u),v3=mul(mul(v,v),v);
 Z f={u2.x-v3.x,u2.y-v3.y};float norm=hypotf(f.x,f.y);
 float s=tanhf(4*norm)/fmaxf(norm,1e-8f);p[i]={s*f.x,s*f.y};
}
extern "C" __global__ void localStep(Z* p,int count,float h){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count){Z z=p[i];p[i]=mul(z,phase(-h*(z.x*z.x+z.y*z.y-1)));}}
extern "C" __global__ void reorder(Z* p,int n,int stride,int bits){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n*n)return;
 int k=i/stride%n,j=__brev((unsigned)k)>>(32-bits);
 if(j>k){int b=i+(j-k)*stride;Z t=p[i];p[i]=p[b];p[b]=t;}
}
extern "C" __global__ void butterfly(Z* p,int n,int stride,int span,int sign){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n*n)return;
 int k=i/stride%span;if(k>=span/2)return;
 int j=i+stride*(span/2);Z a=p[i],b=mul(p[j],phase(sign*6.2831853f*k/span));
 p[i]={a.x+b.x,a.y+b.y};p[j]={a.x-b.x,a.y-b.y};
}
extern "C" __global__ void kinetic(Z* p,int n,float dt){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n*n)return;int j=i;float k2=0;
 for(int k=0;k<3;k++){int m=j%n;j/=n;if(m>n/2)m-=n;k2+=m*m;}
 Z a=mul(p[i],phase(-.5f*dt*k2*(6.2831853f/32)*(6.2831853f/32)));float s=1.f/(n*n*n);p[i]={a.x*s,a.y*s};
}
__device__ float diff(Z a,Z b){return atan2f(a.x*b.y-a.y*b.x,a.x*b.x+a.y*b.y);}
__device__ bool vortex(Z a,Z b,Z c,Z d){return fabsf(diff(a,b)+diff(b,c)+diff(c,d)+diff(d,a))>3.14f;}
extern "C" __global__ void project(Z* p,unsigned* out,int n){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n)return;int x=i%n,y=i/n;unsigned col=0x101820;
 for(int z=1;x<n-1 && y<n-1 && z<n-1;z++){
 int j=i+z*n*n,s=n*n;Z a=p[j];
 if(vortex(a,p[j+1],p[j+1+n],p[j+n])||vortex(a,p[j+n],p[j+n+s],p[j+s])||vortex(a,p[j+s],p[j+s+1],p[j+1])){
 unsigned t=255*z/n;col=((255-t/2)<<16)|((90+t/2)<<8)|t;break;}}
 out[i]=col;
}

extern "C" __global__ void connections(Z* p,int n,int* count,int2* edges,int capacity){
 int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=n*n*n)return;
 int s[3]={1,n,n*n},coord[3]={i%n,i/n%n,i/(n*n)};
 int plus[3],minus[3];for(int k=0;k<3;k++){
 plus[k]=coord[k]==n-1?-(n-1)*s[k]:s[k];
 minus[k]=coord[k]==0?(n-1)*s[k]:-s[k];}
 for(int k=0;k<3;k++){
 int a=plus[(k+1)%3],b=plus[(k+2)%3];
 if(vortex(p[i],p[i+a],p[i+a+b],p[i+b])){
 int j=atomicAdd(count,1);if(j<capacity)edges[j]={i,i+minus[k]};}}
}
