#pragma once
#include "Solver.h"
constexpr Color warm=0xFF9569,rose=0xFF6584,lavender=0xAD98FC,slate=0x101B2B,low=0x0C1523;
constexpr Color swatches[]={0x32D7FF,0xFF517C,0xFFBA49,0x83F654};
constexpr double speeds[]={.25,1,2,4};
const wchar_t* sceneNames[]={L"Twin jets",L"Convection",L"Cylinder",L"Moving lid",L"Still tank"};
const wchar_t* fieldNames[]={L"Dye",L"Temperature",L"Speed",L"Pressure",L"Vorticity",L"Viscosity",L"Fluidity",L"Shear rate",L"Density"};
double left=0,top=0,tw=0,th=0,sideX=0,bottom=0;
double mx=-100,my=-100;
int compareField=-1;
double split=.53;
void chooseComparison(int f){
    compareField=f==cfg.field?(cfg.field==1?5:1):f;
}
void layout(int w,int h){
    windowW=w;windowH=h;
    pixel=std::min(w/1500.,h/940.);W=w/pixel;H=h/pixel;
    double panel=std::clamp(370.+.36*(W-1500),370.,470.);
    sideX=W-panel;
    tw=std::min(sideX-48,(H-320)*16./9);
    th=tw*9./16;left=(sideX-tw)/2;top=133.+std::max(0.,(H-th-334)*.45);
    bottom=top+th;
}
struct Scale {
    double lo=0,hi=1;
    Text l,r,middle;
    Scale(){
        auto& s=sim.stats;
        double a=std::min(s.minT,cfg.cold),b=std::max(s.maxT,cfg.hot);
        double extent=0.;
        switch(cfg.field){
        case 1:
            lo=a;hi=b;l=fmt(L"%.0f °C",lo);r=fmt(L"%.0f °C",hi);break;
        case 2:
            hi=std::max(.01,ceil(s.peak*100)/100);
            l=L"0";r=fmt(L"%.0f cm/s",hi*100);break;
        case 3:
            extent=std::max(.05,ceil(100*cfg.l.rho*sq(s.rms))/100.);
            hi=extent;lo=-extent;
            l=fmt(L"−%.2f",hi);r=fmt(L"+%.2f Pa",hi);break;
        case 4:
            hi=std::max(.1,1.7*s.rmsCurl);lo=-hi;
            l=fmt(L"−%.1f",hi);r=fmt(L"+%.1f s⁻¹",hi);break;
        case 5:case 6:
            lo=log(s.minMu);hi=log(s.maxMu);
            if(hi-lo<.06){double mid=.5*(hi+lo);lo=mid-.03;hi=mid+.03;}
            if(cfg.field==5){
                l=fmt(L"%.2f",1000*exp(lo));r=fmt(L"%.2f mPa·s",1000*exp(hi));
            }else{
                std::swap(hi,lo);lo=-lo;hi=-hi;
                l=fmt(L"%.2f",exp(lo));r=fmt(L"%.2f (Pa·s)⁻¹",exp(hi));
            }
            middle=L"log";break;
        case 7:
            hi=std::max(.1,1.8*s.rmsCurl);
            l=L"0";r=fmt(L"%.1f s⁻¹",hi);break;
        case 8:
            lo=cfg.l.rho*(1.-cfg.l.beta*(b-cfg.base));hi=cfg.l.rho*(1.-cfg.l.beta*(a-cfg.base));
            if(hi-lo<.1){lo-=.05;hi+=.05;}
            l=fmt(L"%.1f",lo);r=fmt(L"%.1f kg/m³",hi);break;
        }
    }
};
void drawField(double x,double y,double w,double h,bool legend=false){
    sim.snapshot();
    int a=int(round(x*pixel)),b=windowH-int(round((y+h)*pixel));
    int u=int(round((x+w)*pixel))-a,v=windowH-int(round(y*pixel))-b;
    glViewport(a,b,u,v);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
    auto& p=sim.view;
    Scale range;
    for(int i=2;i>=0;i--){
        gpu.active(0x84C0+i);glBindTexture(GL_TEXTURE_2D,sim.textures[i]);
    }
    gpu.use(p.pg);
    p.v(gpu.uniform(p.pg,"bounds"),a,b,u,v);
    p.v(gpu.uniform(p.pg,"scale"),range.lo,range.hi,sim.stats.meanP,cfg.l.rho);
    p.v(gpu.uniform(p.pg,"options"),cfg.streaks,cfg.grid,cfg.base,cfg.l.beta);
    gpu.integer(gpu.uniform(p.pg,"field"),cfg.field);
    gpu.integer(gpu.uniform(p.pg,"legend"),legend);
    glRectd(-1,-1,1,1);gpu.use(0);flatView();
}
void arrows(){
    if(!cfg.arrows)return;
    for(int j=0;j<16;j++)for(int i=0;i<28;i++){
        double x=(i+.5)/28,y=(j+.5)/16;
        auto pt=sim.at(x,y);
        double speed=pt.speed();
        if(speed<.0002||pt.blocked)continue;
        double l=left+tw*x,t=bottom-th*y;
        double u=pt.u/speed,v=-pt.v/speed;
        double length=20*sqrt(unit(speed/std::max(.001,.65*sim.stats.peak)))+2;
        double ex=l+.5*u*length,ey=t+.5*v*length;
        for(int k=0;k<2;k++){
            double w=k?1.55:3.55;
            Color col=k?paper:ink;
            line(ex,ey,l-.5*u*length,t-.5*v*length,col,w,.74);
            for(int sign:{1,-1})line(ex,ey,ex-u*5-v*sign*3,ey-v*5+u*sign*3,col,w,.74);
        }
    }
}
void marker(){
    double x=left+tw*cfg.px,y=bottom-th*cfg.py;
    disk(x,y,7,ink,.65);disk(x,y,7,paper,.94,true,1.6);disk(x,y,1.85,cyan);
    double signX=x>left+tw-49?-1.:1.,signY=y<top+39?1.:-1.;
    line(x+6*signX,y+6*signY,x+17*signX,y+17*signY,paper,1.4);
    box(x+28*signX-13,y+21*signY-11,27,22,4,ink,.91);
    label(x+28*signX,y+21*signY,L"P",SMALL,cyan,.5);
}
void legendBar(double x,double y,int field){
    int saved=cfg.field;cfg.field=field;
    if(cfg.field){
        box(x,y-5,339,36,7,ink,.93);
        Scale range;
        label(x+68,y+12,range.l,SMALL,paper,1);
        drawField(x+78,y+8,130,10,true);
        label(x+218,y+12,range.r,SMALL);
    }else{
        x+=187;
        box(x,y-5,152,36,7,ink,.8);
        line(x+12,y+13,x+12+tw/16,y+13,paper,1.5);
        for(int i=0;i<2;i++)line(x+12+i*tw/16,y+9,x+12+i*tw/16,y+17,paper,1.5);
        label(x+140,y+12,L"2 cm",SMALL,paper,1);
    }
    cfg.field=saved;
}
void overlays(){
    if(compareField>=0){
        int saved=cfg.field;cfg.field=compareField;
        int cut=int(round((left+tw*split)*pixel));
        glEnable(GL_SCISSOR_TEST);glScissor(cut,0,windowW-cut,windowH);
        drawField(left,top,tw,th);glDisable(GL_SCISSOR_TEST);
        cfg.field=saved;
    }
    arrows();
    box(left,top,tw,th,0,0x536580,.76,true);
    for(int j=1;j<32;j++){
        double x=left+tw*j/32;
        line(x,top,x,top+(j%4==0?8:4),paper,1,.35);
        line(x,bottom,x,bottom-(j%4==0?8:4),paper,1,.35);
    }
    if(mx>=left&&mx<left+tw&&my>=top&&my<=bottom&&(compareField<0||abs(mx-left-tw*split)>13)){
        if(cfg.tool!=6){
            disk(mx,my,cfg.radius*tw/nx,ink,.82,true,3.);
            disk(mx,my,cfg.radius*tw/nx,cfg.tool==1?swatches[cfg.shade]:paper,.95,true,1.6);
        }
        Probe p=sim.at((mx-left)/tw,(bottom-my)/th);
        double x=mx+234>left+tw?mx-231:mx+17;
        double y=my-70<top?my+18:my-66;
        box(x,y,212,52,7,ink,.93);box(x,y,212,52,7,border,1,true);
        if(p.blocked)label(x+12,y+26,L"Solid wall",BOLD,muted);
        else{
            label(x+12,y+15,fmt(L"%.1f °C     %.2f cm/s",p.temp,p.speed()*100),BOLD);
            label(x+12,y+36,fmt(L"μ  %.3f mPa·s",p.mu*1000),SMALL,cyan);
        }
    }
    double y=bottom-44;
    if(compareField>=0){
        double x=left+tw*split;
        line(x,top,x,bottom,ink,4,.48);line(x,top,x,bottom,paper,1.6,.9);
        double mid=top+th*.62;
        disk(x,mid,15,ink,.95);disk(x,mid,15,paper,.88,true,1.5);
        for(int s:{-1,1}){
            for(int n:{-1,1})line(x+s*8,mid,x+s*4,mid+n*4,paper,1.7);
            int f=s<0?cfg.field:compareField;
            box(x+s*86-72,top+14,144,34,7,ink,.93);
            label(x+s*86,top+30,fieldNames[f],BOLD,s<0?cyan:amber,.5);
        }
        legendBar(x-354,y,cfg.field);
    }
    legendBar(left+tw-354,y,compareField>=0?compareField:cfg.field);
    marker();
    box(left+14,top+14,160,34,7,ink,.87);
    disk(left+31,top+31,4,cfg.paused?amber:cyan);
    label(left+44,top+30,fmt(cfg.paused?L"Paused   %.2f s":L"Live   %.2f s",sim.seconds()),BOLD);
}
