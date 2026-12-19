#pragma once
#include "Window.h"
#include <iomanip>
#include <sstream>

constexpr int nx=512,ny=288, cells=nx*ny;
constexpr double spacing=.000625, dt=1./320;
struct Vec4 {float x,y,z,w;};
using Array=std::vector<Vec4>;
inline double unit(double x){return std::clamp(x,0.,1.);}
inline double sq(double x){return x*x;}
inline void check(bool pass,const char* msg){if(!pass)throw std::runtime_error(msg);}
struct Liquid {
    double rho,mu,n,slope,k,cp,beta;
};
constexpr Liquid liquids[]={
    {998.2,1.002,1.,1.,.598,4182,.000207},
    {900,64,1.,1.6,.16,2010,.00070},
    {1280,640,1.,2.0,.39,2850,.00046},
    {1070,210,.42,1.15,.53,3710,.00031}
};
struct Config {
    Liquid l=liquids[0];
    int scene=0,preset=0,field=0,tool=0,shade=0,tab=0,rate=1;
    double base=26,hot=69,cold=12,speed=.149,g=9.81,diff=.012,radius=12;
    bool variable=true,forced=true,paused=false,arrows=false,streaks=true,grid=false;
    double px=.529,py=.458;
    double mu(double t,double shear=0)const{
        double thermal=variable?exp(log(10.)*247.8*(1./(t+133.15)-1./153.15)*l.slope):1.;
        return std::clamp(l.mu*.001*thermal*pow(1.+sq(.4*shear),.5*(l.n-1.)),.00015,1.5);
    }
    void pick(int n){
        *this=Config();scene=n;
        if(n==1){field=1;base=37;hot=74;px=.38;py=.37;}
        if(n==2){speed=.183;px=.54;py=.46;}
        if(n==3){l=liquids[1];preset=1;speed=.19;py=.88;}
        if(n==4){tool=1;base=20;}
    }
} cfg;
struct Stats {
    double minT=1.e8,maxT=-1.e8,meanT=0,peak=0,rms=0,meanP=0,div=0,dye=0;
    double minMu=1.e8,maxMu=0,rmsCurl=0;
    int count=0;
};
struct Probe {
    bool blocked=false;
    double t=0,x=0,y=0,u=0,v=0,temp=0,mu=0,curl=0,shear=0,pressure=0;
    double speed()const{return hypot(u,v);}
    double fluidity()const{return 1./std::max(mu,1.e-9);}
};
struct Driver {
    GLuint (APIENTRY *createProgram)();
    GLuint (APIENTRY *createShader)(GLenum);
    void (APIENTRY *shaderSource)(GLuint,GLsizei,const char*const*,const GLint*);
    void (APIENTRY *compileShader)(GLuint);
    void (APIENTRY *attachShader)(GLuint,GLuint);
    void (APIENTRY *deleteShader)(GLuint);
    void (APIENTRY *linkProgram)(GLuint);
    void (APIENTRY *shaderInfo)(GLuint,GLenum,GLint*);
    void (APIENTRY *programInfo)(GLuint,GLenum,GLint*);
    void (APIENTRY *shaderLog)(GLuint,GLsizei,GLsizei*,char*);
    void (APIENTRY *programLog)(GLuint,GLsizei,GLsizei*,char*);
    void (APIENTRY *use)(GLuint);
    GLint (APIENTRY *uniform)(GLuint,const char*);
    void (APIENTRY *integer)(GLint,GLint);
    void (APIENTRY *scalar)(GLint,float);
    void (APIENTRY *vector4)(GLint,float,float,float,float);
    void (APIENTRY *buffers)(GLsizei,GLuint*);
    void (APIENTRY *bind)(GLenum,GLuint);
    void (APIENTRY *bindBase)(GLenum,GLuint,GLuint);
    void (APIENTRY *data)(GLenum,ptrdiff_t,const void*,GLenum);
    void (APIENTRY *dispatch)(GLuint,GLuint,GLuint);
    void (APIENTRY *barrier)(GLbitfield);
    void (APIENTRY *bindImage)(GLuint,GLuint,GLint,GLboolean,GLint,GLenum,GLenum);
    void (APIENTRY *active)(GLenum);
    void load(){
#define FN(d,s) d=glProc<decltype(d)>("gl" #s)
        FN(createProgram,CreateProgram);FN(createShader,CreateShader);FN(shaderSource,ShaderSource);
        FN(compileShader,CompileShader);FN(attachShader,AttachShader);FN(deleteShader,DeleteShader);
        FN(linkProgram,LinkProgram);FN(shaderInfo,GetShaderiv);FN(programInfo,GetProgramiv);
        FN(shaderLog,GetShaderInfoLog);FN(programLog,GetProgramInfoLog);FN(use,UseProgram);
        FN(uniform,GetUniformLocation);FN(integer,Uniform1i);FN(scalar,Uniform1f);FN(vector4,Uniform4f);
        FN(buffers,GenBuffers);FN(bind,BindBuffer);FN(bindBase,BindBufferBase);FN(data,BufferData);
        FN(dispatch,DispatchCompute);FN(barrier,MemoryBarrier);FN(bindImage,BindImageTexture);
        FN(active,ActiveTexture);
#undef FN
    }
    GLuint link(const std::string& src,bool compute){
        GLuint pg=createProgram();
        GLint ok=0;char log[8192]{};
        auto compile=[&](GLenum type,const char* text){
            GLuint id=createShader(type);
            shaderSource(id,1,&text,nullptr);compileShader(id);
            shaderInfo(id,0x8B81,&ok);
            if(!ok){shaderLog(id,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            attachShader(pg,id);deleteShader(id);
        };
        if(compute)compile(0x91B9,src.c_str());
        else{
            compile(0x8B31,"#version 430 compatibility\nvoid main(){gl_Position=gl_Vertex;}");
            compile(0x8B30,src.c_str());
        }
        linkProgram(pg);programInfo(pg,0x8B82,&ok);
        if(!ok){programLog(pg,sizeof(log),nullptr,log);throw std::runtime_error(log);}
        return pg;
    }
} gpu;
struct Program {
    GLuint pg=0;
    GLint scene,action,side,stride,rows,offset,coarse,liquid,thermal,setup,paint,hand,run,relax;
    void init(const std::string& str,bool compute=true){
        pg=gpu.link(str,compute);
#define U(a) a=gpu.uniform(pg,#a)
        U(scene);U(action);U(side);U(stride);U(rows);U(offset);U(coarse);
        U(liquid);U(thermal);U(setup);U(paint);U(hand);U(run);U(relax);
#undef U
    }
    void v(GLint loc,double x,double y,double z,double w){
        if(loc>=0)gpu.vector4(loc,float(x),float(y),float(z),float(w));
    }
    void settings(double seconds){
        auto& l=cfg.l;
        gpu.use(pg);
        if(scene>=0)gpu.integer(scene,cfg.scene);
        v(liquid,l.rho,l.mu*.001,l.n,l.slope);
        v(thermal,l.k,l.cp,l.beta,cfg.g);
        v(setup,cfg.base,cfg.hot,cfg.cold,cfg.speed);
        v(run,seconds,cfg.forced,cfg.variable,cfg.diff*1.e-6);
    }
};
struct Simulation {
    Program pass[15],view;
    GLuint textures[3]{},storage[6]{};
    int steps=0,levelStart[6]{};
    double seconds()const{return steps*dt;}
    Array flow=Array(cells),inkField=Array(cells),info=Array(cells);
    Stats stats;
    std::vector<Probe> history;
    bool dirty=true;
    void init(const fs::path& folder){
        gpu.load();
        auto read=[&](const wchar_t* name){
            std::ifstream file(folder/name,std::ios::binary);
            check(bool(file),"Keep Flow.comp and View.frag beside Fluid.exe.");
            return std::string(std::istreambuf_iterator<char>(file),{});
        };
        auto file=read(L"Flow.comp");
        for(int i=0;i<15;i++){
            try{pass[i].init("#version 430 compatibility\n#define PASS "+std::to_string(i)+"\n"+file);}
            catch(const std::exception& e){throw std::runtime_error("Flow.comp pass "+std::to_string(i)+"\n"+e.what());}
        }
        view.init(read(L"View.frag"),false);
        for(int i=0;i<5;i++)levelStart[i+1]=levelStart[i]+(cells>>(i*2));
        int bytes[]={32*cells,32*cells,32*cells,16*cells,4*cells,16*levelStart[5]};
        gpu.buffers(6,storage);
        for(int i=0;i<6;i++){
            gpu.bind(0x90D2,storage[i]);gpu.data(0x90D2,bytes[i],nullptr,0x88E8);
            gpu.bindBase(0x90D2,i,storage[i]);
        }
        glGenTextures(3,textures);
        for(int i=0;i<3;i++){
            glBindTexture(GL_TEXTURE_2D,textures[i]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            glTexImage2D(GL_TEXTURE_2D,0,0x8814,nx,ny,0,GL_RGBA,GL_FLOAT,nullptr);
            gpu.bindImage(i,textures[i],0,FALSE,0,0x88B9,0x8814);
        }
        check(!glGetError(),"Unable to allocate the simulation buffers.");
    }
    void select(int n,int level=0){
        Program& p=pass[n];
        p.settings(seconds());
        gpu.integer(p.stride,nx>>level);gpu.integer(p.rows,ny>>level);
        gpu.integer(p.offset,levelStart[level]);gpu.integer(p.coarse,levelStart[level+1]);
    }
    void launch(int level=0){
        gpu.dispatch(((nx>>level)+15)/16,((ny>>level)+7)/8,1);
        gpu.barrier(0x2000);
    }
    void doPass(int n,int level=0){select(n,level);launch(level+(n==8));}
    void reset(){steps=0;history.clear();doPass(0);dirty=true;}
    void brush(int tool,double x,double y,double x0,double y0,double u=0,double v=0){
        select(1);
        auto& q=pass[1];gpu.integer(q.action,tool);
        q.v(q.paint,x*nx-.5,y*ny-.5,x0*nx-.5,y0*ny-.5);
        q.v(q.hand,cfg.radius,u,v,cfg.shade);launch();
        if(tool==4||tool==5)doPass(13);
        dirty=true;
    }
    void relaxAt(int level,int pairs,double omega){
        select(7,level);
        gpu.scalar(pass[7].relax,float(omega));
        for(int k=0;k<pairs*2;k++){
            gpu.integer(pass[7].side,k%2);launch(level);
        }
    }
    void pressure(){
        doPass(6);
        for(int j=0;j<4;j++){relaxAt(j,2,1.08);doPass(8,j);}
        relaxAt(4,15,1.65);
        for(int j=3;j>=0;j--){doPass(9,j);relaxAt(j,2,1.02);}
        doPass(10);
    }
    void step(){
        doPass(2);doPass(3);doPass(4);
        // More iterations for large viscosity. The last result goes back to a.
        double visc=cfg.mu(std::min({cfg.base,cfg.hot,cfg.cold}));
        int iterations=visc<.004?4:visc<.035?8:visc<.25?16:36;
        select(5);
        for(int i=0;i<iterations;i++){
            gpu.integer(pass[5].side,i%2);launch();
        }
        pressure();steps++;dirty=true;
    }
    void snapshot(){
        if(!dirty)return;
        doPass(11);gpu.barrier(0x20|0x8|0x100);
        dirty=false;
    }
    Probe at(double x,double y)const{
        int i=std::clamp(int(x*nx),0,nx-1)+nx*std::clamp(int(y*ny),0,ny-1);
        auto f=flow[i],z=info[i];
        return {f.w>.5,seconds(),x*.32,y*.18,f.x,f.y,f.z,z.x,z.y,z.z,z.w-stats.meanP};
    }
    void observe(bool record=true){
        snapshot();gpu.active(0x84C0);
        for(int i=0;i<3;i++){
            glBindTexture(GL_TEXTURE_2D,textures[i]);
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,(i==0?flow:i==1?inkField:info).data());
        }
        Stats q;
        for(int i=0;i<cells;i++){
            auto f=flow[i],z=info[i],d=inkField[i];
            if(f.w>.5)continue;
            double vv=sq(f.x)+sq(f.y);
            q.minT=std::min(q.minT,double(f.z));q.maxT=std::max(q.maxT,double(f.z));
            q.meanT+=f.z;q.rms+=vv;q.peak=std::max(q.peak,vv);
            q.minMu=std::min(q.minMu,double(z.x));q.maxMu=std::max(q.maxMu,double(z.x));
            q.meanP+=z.w;q.rmsCurl+=sq(z.y);q.div+=sq(d.w);q.dye+=d.x+d.y+d.z;q.count++;
        }
        int count=std::max(1,q.count);
        if(!q.count){q.minT=q.maxT=cfg.base;q.minMu=q.maxMu=cfg.mu(cfg.base);}
        q.meanT/=count;q.meanP/=count;q.peak=sqrt(q.peak);q.div=sqrt(q.div/count);
        q.rms=sqrt(q.rms/count);q.rmsCurl=sqrt(q.rmsCurl/count);
        check(std::isfinite(q.rms+q.div+q.meanP+q.meanT+q.rmsCurl+q.dye),"A field is not finite.");
        stats=q;
        if(record){
            auto p=at(cfg.px,cfg.py);
            if(!history.empty()&&history.back().t==p.t)history.pop_back();
            if(history.size()>24000)history.erase(history.begin(),history.begin()+12000);
            history.push_back(p);
        }
    }
    void advance(int n,bool record=true){
        for(int i=0;i<n;i++){step();if(record&&steps%16==0)observe();}
    }
} sim;
