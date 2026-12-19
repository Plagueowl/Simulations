#pragma once
#include "Solver.h"

namespace water {
constexpr double cell=.006, stepTime=.002, rho=998.2, parcelKg=rho*cell*cell*cell/8.;
constexpr int nodes=64*56*40,columns=64*40,maxBodies=12;
constexpr double playback[]={.1,.25,.5,1.};
struct V {
    double x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    double len()const{return sqrt(dot(*this));}
    Vec4 pack(double w)const{return {float(x),float(y),float(z),float(w)};}
};
struct Body {
    V pos,vel;
    double r,density,wet=0;
    int material;
    bool cube;
    double volume()const{return pow(r*cell,3)*(cube?8.:4*pi/3);}
    double mass()const{return volume()*density;}
    double fraction(double height)const{
        double f=unit((height-pos.y+r)/(2*r));
        return cube?f:f*f*(3-2*f);
    }
};
struct Spark {V p,v;double radius,age,lifetime;int kind;};
struct Sample {double time,crest,trough,temp,peakTemp,steam,speed,objectY,immersion;int drops;};
struct Kernel:Program {
    GLint count,number,parity,drive,touch,options;
    void build(const std::string& source){
        init(source);count=gpu.uniform(pg,"count");number=gpu.uniform(pg,"number");
        parity=gpu.uniform(pg,"parity");drive=gpu.uniform(pg,"drive");
        touch=gpu.uniform(pg,"touch");options=gpu.uniform(pg,"options");
    }
};
struct Settings {
    int scene=0,rate=1,material=3,field=0;
    bool cube=false,paused=false,heater=false,wavemaker=false;
    double density=7850,radius=5.5,drop=15,gravity=9.81,viscosity=1,base=22,power=8,level=18;
    double aimX=32,aimZ=20,amplitude=9;
    double yaw=.39,pitch=.40,zoom=1;
};
struct Tank : Settings {
    Kernel pass[14];Program view;
    GLuint storage[7]{},volume=0;
    void(APIENTRY *tex3)(GLenum,GLint,GLint,GLsizei,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*)=nullptr;
    void(APIENTRY *upload)(GLenum,ptrdiff_t,ptrdiff_t,const void*)=nullptr;
    void(APIENTRY *readBack)(GLenum,ptrdiff_t,ptrdiff_t,void*)=nullptr;
    int count=0,ticks=0,warmCount=1,airborne=0;
    bool ready=false,dirty=true;
    std::array<int,64+4*columns> stat{};
    std::vector<Body> items;
    std::vector<Spark> sparks;
    std::vector<Sample> history;
    std::mt19937 rng{145};
    double peakT=0,meanT=0,steam=0,crest=0,trough=0,maxV=0,boiling=0;
    double pulseX=0,pulseZ=0,impulse=0,bubbleBudget=0,impact=0;
    double time()const{return ticks*stepTime;}
    double rand01(){return double(rng())/4294967296.;}
    double kg()const{return count*parcelKg-steam;}
    double height()const{
        double v=kg()/rho;
        for(const auto& item:items)v+=item.volume()*item.wet;
        return v/(64*40*cell*cell*cell);
    }
    void bind(bool useTank){
        for(int i=0;i<6;i++)gpu.bindBase(0x90D2,i,useTank?storage[i]:sim.storage[i]);
        gpu.bindBase(0x90D2,6,useTank?storage[6]:0);
    }
    void init(const fs::path& path){
        if(ready){bind(true);return;}
        tex3=glProc<decltype(tex3)>("glTexImage3D");
        upload=glProc<decltype(upload)>("glBufferSubData");
        readBack=glProc<decltype(readBack)>("glGetBufferSubData");
        auto text=[&](const wchar_t* s){
            std::ifstream f(path/s,std::ios::binary);
            check(bool(f),"Keep Tank.comp and Tank.frag beside Fluid.exe");
            return std::string(std::istreambuf_iterator<char>(f),{});
        };
        auto source=text(L"Tank.comp");
        for(int i=0;i<14;i++){
            try{pass[i].build("#version 430 compatibility\n#define PASS "+std::to_string(i)+"\n"+source);}
            catch(const std::exception& e){throw std::runtime_error("Tank.comp "+std::to_string(i)+" "+e.what());}
        }
        view.init(text(L"Tank.frag"),false);
        gpu.buffers(7,storage);
        int bytes[]={32*columns*8*26,32*nodes,32*nodes,16*nodes,48*maxBodies,int(sizeof(stat)),16*nodes*8};
        for(int i=0;i<7;i++){
            gpu.bind(0x90D2,storage[i]);gpu.data(0x90D2,bytes[i],nullptr,0x88E8);
        }
        bind(true);
        glGenTextures(1,&volume);gpu.active(0x84C0);glBindTexture(0x806F,volume);
        for(int wrap:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,0x8072})glTexParameteri(0x806F,wrap,0x812F);
        glTexParameteri(0x806F,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(0x806F,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        tex3(0x806F,0,0x881A,128,112,80,0,GL_RGBA,GL_FLOAT,nullptr);
        gpu.bindImage(3,volume,0,TRUE,0,0x88B9,0x881A);
        check(glGetError()==GL_NO_ERROR,"3D buffers could not be allocated");
        ready=true;
    }
    void sendBodies(){
        if(items.empty())return;
        Vec4 rows[maxBodies*3]{};
        int i=0;
        for(auto& item:items){
            rows[i++]=item.pos.pack(item.r);rows[i++]=item.vel.pack(item.cube);
            rows[i++]={float(item.density),float(item.material),float(item.wet),0.f};
        }
        gpu.bind(0x90D2,storage[4]);upload(0x90D2,0,i*sizeof(Vec4),rows);
    }
    void run(int n,int size=nodes,double temp=-1){
        auto& k=pass[n];gpu.use(k.pg);
        if(k.count>=0)gpu.integer(k.count,count);
        if(k.number>=0)gpu.integer(k.number,int(items.size()));
        k.v(k.setup,gravity,viscosity,base,level);
        double heat=heater?power*1000.*stepTime/(std::max(1,warmCount)*parcelKg*4182.):0.;
        k.v(k.drive,time(),wavemaker?amplitude:0.,std::min(heat,.25),boiling);
        k.v(k.touch,pulseX,pulseZ,impulse,5.);
        k.v(k.options,temp,0,ticks==0,0);
        for(int iter=0;iter<(n==6?38:1);iter++){
            if(n==6)gpu.integer(k.parity,iter&1);
            gpu.dispatch((size+127)/128,1,1);gpu.barrier(0x2000);
        }
    }
    void prepare(){
        if(!dirty)return;
        run(9,8*nodes);run(10,count);run(11,8*nodes);
        gpu.barrier(0x20|0x8|0x100);
        dirty=false;
    }
    int column(double x,double z)const{
        return 64+4*(std::clamp(int(x),0,63)+64*std::clamp(int(z),0,39));
    }
    double surface(double x,double z)const{
        if(!ticks)return level;
        double a=0;
        for(int k=-1;k<=1;k++)for(int j=-1;j<=1;j++)a+=stat[column(x+k,z+j)]*.001;
        return std::clamp(a/9.,0.,56.);
    }
    void reset(){
        ticks=0;count=columns*int(level)*8;warmCount=7800;
        history.clear();items.clear();sparks.clear();rng.seed(145);
        airborne=0;meanT=peakT=base;steam=boiling=impulse=impact=bubbleBudget=maxV=0;
        crest=trough=level;dirty=true;
        run(0,count);run(1);
        if(scene==0)release();
        record();
    }
    void choose(int index){
        static_cast<Settings&>(*this)=Settings{};
        scene=index;
        if(index==1){wavemaker=true;rate=2;}
        if(index==2){base=100;heater=true;rate=2;power=10;}
        if(index==3){rate=2;material=0;density=550;}
        reset();
    }
    void temperature(double value){
        base=meanT=peakT=value;
        run(12,count,value);dirty=true;
        if(value<100.)boiling=0.;
    }
    void ripple(double x,double z,double strength=.92){
        pulseX=x;pulseZ=z;impulse=strength;
    }
    bool release(){
        if(items.size()>=maxBodies)return false;
        double x=std::clamp(aimX,radius+.25,63.75-radius);
        double z=std::clamp(aimZ,radius+.25,39.75-radius);
        double y=std::min(55.98-radius,height()+radius+drop);
        for(auto& ob:items)if(abs(ob.pos.x-x)<radius+ob.r&&abs(ob.pos.z-z)<radius+ob.r)
            y=std::max(y,ob.pos.y+ob.r+radius+.25);
        if(y+radius>56.)return false;
        items.push_back({{x,y,z},{},radius,density,0.,material,cube});
        sendBodies();return true;
    }
    void advanceObjects(){
        for(auto& ob:items){
            double sea=height();
            V current{};
            double levelSum=0;
            for(int i=0;i<12;i++){
                double angle=i*pi/6.;
                double x=ob.pos.x+(ob.r+1.7)*cos(angle),z=ob.pos.z+(ob.r+1.7)*sin(angle);
                levelSum+=surface(x,z);
                if(ticks){
                    int k=column(x,z);current.x+=stat[k+2]*.0001;current.z+=stat[k+3]*.0001;
                }
            }
            current=current*(.55/12.);
            sea+=.65*std::clamp(levelSum/12.-sea,-3.,3.);
            double wet=ob.fraction(sea);
            V rel=ob.vel-current;
            double area=(ob.cube?4.:pi)*sq(ob.r*cell);
            double resistance=.5*rho*(ob.cube?1.05:.47)*area*rel.len()+6*pi*.001*viscosity*ob.r*cell;
            double mass=ob.mass(),effective=mass+.45*wet*ob.volume()*rho;
            double up=gravity*(rho*ob.volume()*wet-mass);
            double speedAtEntry=std::max(0.,-ob.vel.y);
            if(ob.wet<=.0&&wet>0.)impact=speedAtEntry;
            // Added mass grows during entry. This term prevents light balls
            // passing through the liquid as if it were empty space.
            double added=.45*rho*ob.volume()*std::max(0.,wet-ob.wet)/stepTime;
            double damp=stepTime*(resistance*wet+added)/effective;
            ob.vel=(ob.vel+V{0.,up*stepTime/effective,0.}+current*damp)*(1./(1.+damp));
            ob.pos=ob.pos+ob.vel*(stepTime/cell);ob.wet=wet;
        }
        for(int passIndex=0;passIndex<3;passIndex++){
            for(size_t j=0;j<items.size();j++)for(size_t k=0;k<j;k++){
                Body& a=items[j];Body& b=items[k];
                V d=a.pos-b.pos;double distance=d.len(),depth=a.r+b.r-distance;
                V norm=distance>1.e-7?d*(1./distance):V{0.,1.,0.};
                if(a.cube||b.cube){
                    V f=d;double span=a.cube?a.r:b.r;
                    if(a.cube!=b.cube){
                        f=f-V{std::clamp(d.x,-span,span),std::clamp(d.y,-span,span),std::clamp(d.z,-span,span)};
                        if(f.len()>1.e-7){norm=f*(1./f.len());depth=(a.cube?b.r:a.r)-f.len();}
                    }else{
                        double s=std::max({abs(d.x),abs(d.y),abs(d.z)});
                        depth=a.r+b.r-s;
                        norm=s==abs(d.x)?V{d.x<0?-1.:1.,0,0}:s==abs(d.y)?V{0,d.y<0?-1.:1.,0}:V{0,0,d.z<0?-1.:1.};
                    }
                }
                if(depth<=0.)continue;
                double ma=a.mass(),mb=b.mass(),f=mb/(ma+mb);
                a.pos=a.pos+norm*(depth*f);b.pos=b.pos-norm*(depth*(1-f));
                double jv=std::max(0.,-(a.vel-b.vel).dot(norm)*1.28);
                a.vel=a.vel+norm*(jv*f);b.vel=b.vel-norm*(jv*(1-f));
            }
            for(auto& ob:items){
                auto barrier=[&](double& p,double& v,double extent){
                    if(p<ob.r){p=ob.r;v=std::max(0.,-.18*v);}
                    if(p>extent-ob.r){p=extent-ob.r;v=std::min(0.,-.18*v);}
                };
                barrier(ob.pos.x,ob.vel.x,64);barrier(ob.pos.y,ob.vel.y,56);barrier(ob.pos.z,ob.vel.z,40);
                if(ob.pos.y<=ob.r+.001){ob.vel.x*=.975;ob.vel.z*=.975;}
            }
        }
        sendBodies();
    }
    void vapour(){
        double lost=stat[5]*parcelKg/1.e6;
        steam+=lost;
        double strength=unit(lost*2257000./(stepTime*8500.));
        boiling+=.048*(strength-boiling);
        bubbleBudget+=lost/1.15e-5;
        while(bubbleBudget>=1.){
            bubbleBudget-=1.;
            int bin=0;double remaining=stat[5]*rand01();
            for(;bin<39;bin++){remaining-=stat[16+bin];if(remaining<=0)break;}
            double x=8*(bin%8+rand01()),z=8*(bin/8+rand01());
            sparks.push_back({{x,.8,z},{(rand01()-.5)*3,12.+12*rand01(),(rand01()-.5)*3},.28+.62*rand01(),0,2.,0});
        }
        for(auto& s:sparks){
            s.age+=stepTime;
            if(s.kind==0){
                s.v.y+=stepTime*(110.-1.4*s.v.y);
                s.p.x+=.025*cos(time()*23.+s.p.z);
                s.p.z+=.023*sin(time()*19.+s.p.x);
                s.p=s.p+s.v*stepTime;
                if(s.p.y>=surface(s.p.x,s.p.z)){
                    s.kind=1;s.age=0;s.lifetime=.65+1.2*rand01();
                    s.v={(rand01()-.5)*8.,10.+11.*rand01(),(rand01()-.5)*8.};
                }
            }else{
                s.p=s.p+s.v*stepTime;
                s.p.x+=.007*sin(time()*5.+s.p.z*.22);
            }
        }
        sparks.erase(std::remove_if(sparks.begin(),sparks.end(),[](const Spark& s){return s.age>s.lifetime;}),sparks.end());
    }
    void record(){
        if(history.size()>9000)history.erase(history.begin(),history.begin()+3000);
        history.push_back({time(),crest,trough,meanT,peakT,steam,maxV,
            items.empty()?0:items.back().pos.y,items.empty()?0:items.back().wet,airborne});
    }
    void step(){
        advanceObjects();
        run(1);run(2,count);run(3);run(4);run(5);run(6);run(7);run(8,count);run(13,columns);
        gpu.barrier(0x200);
        gpu.bind(0x90D2,storage[5]);readBack(0x90D2,0,sizeof(stat),stat.data());
        impulse=0.;ticks++;dirty=true;
        meanT=stat[1]*100./std::max(1,stat[0]);peakT=stat[2]*.01;
        warmCount=std::max(1,stat[3]);maxV=.001*stat[4];airborne=stat[6];
        vapour();crest=0;trough=56;
        for(int j=1;j<40;j+=2)for(int k=1;k<64;k+=2){
            double l=surface(k,j);crest=std::max(crest,l);trough=std::min(trough,l);
        }
        if(ticks%8==0)record();
        if(kg()<.22)heater=false;
    }
    void advance(int n){for(int i=0;i<n;i++)step();}
} pool;
}
