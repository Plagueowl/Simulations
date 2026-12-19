#pragma once
#include "Field.h"

enum Action {NONE,TANK,SCENE,PLAY,STEP,RESET,HELP,SPEED,MAP,PRESET,TAB,
    VISC,DENSITY,INDEX,SENSITIVITY,DRIVE,GRAVITY,KCOND,CAPACITY,EXPAND,DIFF,
    BASE,HOT,COLD,VARIABLE,FORCE,UNIFORM,ARROWS,STREAKS,GRID,TOOL,COLOUR,
    BRUSH,CLEAR,EXPORT,HISTORY,COMPARE,DIVIDER,EQUATIONS,SCALE3D,
    AIM3,MODE3,SHAPE3,MAT3,RADIUS3,HEIGHT3,DENSITY3,DROP3,CLEAR3,
    WAVE3,HEATER3,BOIL3,POWER3,TEMP3,VISC3,GRAV3,LEVEL3,FORCE3,
    RIPPLE3,HOME3,TAB3,EXPORT3,PRESET3,ZOOM3};
bool in3D=false;
struct Target{
    Action action=NONE;
    int choice=0;
    double x=0,y=0,w=0,h=0;
    bool inside(double a,double b)const{return a>=x&&a<=x+w&&b>=y&&b<=y+h;}
} drag;
std::vector<Target> targets;
bool guide=false,equations=false;
int metric=0;
Text toast;
ULONGLONG until=0;
void note(const Text& message){
    toast=message;until=GetTickCount64()+3300;
}
Target hit(double x,double y){
    for(auto i=targets.rbegin();i!=targets.rend();++i)if(i->inside(x,y))return *i;
    return {};
}
bool control(double x,double y,double w,double h,Action act,int choice=0){
    targets.push_back({act,choice,x,y,w,h});
    return targets.back().inside(mx,my);
}
void button(double x,double y,double w,double h,const Text& title,Action act,int choice=0,
            bool on=false,Font font=BOLD,Color tint=cyan){
    bool hi=control(x,y,w,h,act,choice);
    box(x,y,w,h,7,on?0x123B3D:hi?0x293C56:0x182538);
    if(on)box(x,y,w,h,7,tint,.55,true);
    label(x+w/2,y+h/2-1,title,font,on?tint:hi?paper:0xC7D5E7,.5);
}
void headerBar(){
    rect(0,0,W,72,ink);rect(0,71,W,1,border);
    for(int k=0;k<3;k++){
        width(3.6);color(k==0?cyan:k==1?0x47BBFD:0x767DFF);
        glBegin(GL_LINE_STRIP);
        for(int i=0;i<=50;i++){
            double f=i/50.;
            glVertex2d(26+36*f,27+k*9+4*sin(tau*(f+.18)));
        }
        glEnd();
    }
    label(76,35,L"Fluid",TITLE);
    double x=166;
    for(int i=0;i<5;i++){
        double w=typeface.measure(BOLD,sceneNames[i])+28;
        bool hi=control(x,0,w,71,SCENE,i);
        if(hi)rect(x,1,w,70,slate);
        label(x+w/2,35,sceneNames[i],BOLD,i==cfg.scene?cyan:hi?paper:muted,.5);
        if(i==cfg.scene)rect(x+9,69,w-18,3,cyan);
        x+=w;
    }
    x=W-507;
    button(x-236,16,103,39,L"3D tank",SCALE3D,0,true);
    button(x-123,16,113,39,L"Compare",COMPARE,0,compareField>=0);
    button(x,16,82,39,L"Guide",HELP);
    button(x+92,16,90,39,L"Reset",RESET);
    button(x+192,16,81,39,fmt(cfg.rate==0?L"%.2f×":L"%.0f×",speeds[cfg.rate]),SPEED);
    button(x+283,16,78,39,L"Step",STEP);
    bool hi=control(W-135,16,111,39,PLAY);
    box(W-135,16,111,39,7,hi?0x8AF4DD:cyan);
    if(cfg.paused){
        color(ink);glBegin(GL_TRIANGLES);glVertex2d(W-114,28);glVertex2d(W-114,43);glVertex2d(W-103,35.5);glEnd();
    }else{
        rect(W-115,28,4,15,ink);rect(W-108,28,4,15,ink);
    }
    label(W-68,34,cfg.paused?L"Play":L"Pause",BOLD,ink,.5);
}
void mapBar(){
    double total=0;
    for(auto n:fieldNames)total+=typeface.measure(BOLD,n);
    double pad=(tw-total)/9.;
    double x=left;
    for(int i=0;i<9;i++){
        double w=typeface.measure(BOLD,fieldNames[i])+pad;
        bool hi=control(x,top-48,w-3,34,MAP,i);
        if(i==cfg.field||hi)box(x,top-48,w-3,34,6,i==cfg.field?0x1B3546:slate);
        label(x+w*.5-1,top-32,fieldNames[i],BOLD,i==cfg.field?0x7FE5FF:i==compareField?amber:hi?paper:muted,.5);
        if(i==compareField)rect(x+9,top-14,w-20,2,amber);
        x+=w;
    }
}
struct Slider{
    double& ref;double a,b,step;bool log=false;
    double fraction()const{return unit(log?std::log(ref/a)/std::log(b/a):(ref-a)/(b-a));}
    void change(double t){
        double v=log?a*pow(b/a,t):a+(b-a)*t;
        ref=std::clamp(round(v/step)*step,a,b);
    }
};
Slider setting(Action a){
    switch(a){
    case VISC:return {cfg.l.mu,.3,1000,.01,true};
    case DENSITY:return {cfg.l.rho,750,1450,1};
    case INDEX:return {cfg.l.n,.3,1.3,.01};
    case SENSITIVITY:return {cfg.l.slope,.1,2.8,.01};
    case DRIVE:return {cfg.speed,0,.26,.001};
    case GRAVITY:return {cfg.g,0,19.62,.01};
    case KCOND:return {cfg.l.k,.05,5,.01,true};
    case CAPACITY:return {cfg.l.cp,1200,5200,10};
    case EXPAND:return {cfg.l.beta,.0,.001,.000001};
    case DIFF:return {cfg.diff,0.,10.,.001};
    case BASE:return {cfg.base,5,90,1};
    case HOT:return {cfg.hot,25,95,1};
    case COLD:return {cfg.cold,5,24,1};
    default:return {cfg.radius,3,60,1};
    }
}
void track(double x,double y,double w,Action act,Color tint=cyan){
    bool hi=control(x,y-12,w,24,act);
    double pos=w*setting(act).fraction();
    box(x,y-2,w,4,2,0x26374D);
    if(pos>3)box(x,y-2,pos,4,2,tint,.89);
    disk(x+pos,y,hi||drag.action==act?10:8,tint,.14);disk(x+pos,y,5.5,tint);disk(x+pos,y,2,paper);
}
void switchBox(double x,double y,Text title,Action act,bool on){
    bool hi=control(x,y-14,typeface.measure(BOLD,title)+37,30,act);
    box(x,y-7,16,16,4,on?cyan:dim,1.,!on);
    if(on){
        line(x+3,y,x+7,y+4,ink,2);line(x+7,y+4,x+13,y-3,ink,2);
    }
    label(x+25,y,title,BOLD,on||hi?paper:muted);
}
void tools(){
    double x=left,y=bottom+14;
    const wchar_t* names[]={L"Stir",L"Dye",L"Heat",L"Cool",L"Wall",L"Erase",L"Probe"};
    for(int i=0;i<7;i++){
        double w=typeface.measure(BOLD,names[i])+33;
        button(x,y,w,35,names[i],TOOL,i,i==cfg.tool,BOLD,i==2?warm:i==3?blue:cyan);
        x+=w+6;
    }
    x+=12;
    for(int i=0;i<4;i++){
        bool hi=control(x-2,y+1,29,34,COLOUR,i);
        disk(x+12,y+17,9,swatches[i]);if(hi||cfg.shade==i)disk(x+12,y+17,12,paper,.94,true,1.5);
        x+=30;
    }
    x+=12;
    label(x,y+16,L"Radius",BOLD,muted);
    double end=left+tw;
    track(x+66,y+18,end-x-249,BRUSH);
    label(end-109,y+16,fmt(L"%.1f mm",cfg.radius*spacing*1000),SMALL,paper,1);
    button(end-96,y,96,35,L"Clear dye",CLEAR,0,false,SMALL);
}
void curve(double l,double y,double w){
    auto p=sim.at(cfg.px,cfg.py);
    double rate=p.blocked?0.:p.shear;
    label(l,y,L"Viscosity vs temperature",BOLD);
    label(l+w,y,L"mPa·s",SMALL,muted,1);
    y+=24;
    double h=79,r=l+w;
    double high=1000*cfg.mu(5,rate),lowMu=1000*cfg.mu(95,rate);
    double range=std::max(high-lowMu,high*.12);
    double lower=(high+lowMu-range)*.5;
    double start=l+62;
    for(int i=0;i<3;i++){
        line(start,y+i*h*.5,r,y+i*h*.5,border);
        double a=lower+(1.-i*.5)*range;
        label(start-8,y+i*h*.5,fmt(a<10?L"%.2f":L"%.1f",a),SMALL,muted,1);
    }
    auto coord=[&](double t){return y+h*unit(1.-(1000*cfg.mu(t,rate)-lower)/range);};
    width(2.4);glBegin(GL_LINE_STRIP);
    for(int j=0;j<=120;j++){
        double u=j/120.;
        color(j<40?blue:j<80?cyan:warm);
        glVertex2d(start+(r-start)*u,coord(5.+90*u));
    }
    glEnd();
    if(!p.blocked){
        double tx=start+(r-start)*unit((p.temp-5)/90.);
        line(tx,y,tx,y+h,paper,1.2,.4);
        disk(tx,coord(p.temp),5,paper);disk(tx,coord(p.temp),2.8,cyan);
    }
    for(int j=0;j<3;j++)label(start+(r-start)*j/2,y+h+16,fmt(L"%d °C",5+j*45),SMALL,muted,j*.5);
}
void panel(){
    double l=sideX+23,r=W-23,w=r-l;
    double y=102;
    rect(sideX,72,W-sideX,H-72,low);rect(sideX,72,1,H-72,border);
    label(l,y,L"LIQUID",SMALL,muted,0,1.7);
    label(r,y,cfg.preset<0?L"Custom":cfg.preset==0?L"Water fit":L"Example values",SMALL,cyan,1);
    const wchar_t* labels[]={L"Water",L"Oil",L"Syrup",L"Shear thinning"};
    for(int i=0;i<4;i++){
        button(l+(i%2)*(w+8)*.5,y+19+(i/2)*42,(w-8)/2,35,labels[i],PRESET,i,cfg.preset==i);
    }
    y+=119;
    const wchar_t* tabs[]={L"Flow",L"Heat",L"Readings"};
    rect(l,y+20,w,1,border);
    for(int i=0;i<3;i++){
        bool hi=control(l+w*i/3,y-20,w/3,40,TAB,i);
        label(l+w*(i+.5)/3,y,tabs[i],BOLD,i==cfg.tab?cyan:hi?paper:muted,.5);
        if(i==cfg.tab)rect(l+w*i/3,y+18,w/3,3,cyan);
    }
    y+=50;
    double gap=53+(H-940)*.026;
    auto slide=[&](Text name,Action a,Text val,Color tint=cyan){
        label(l,y,name,NORMAL,0xD5DFEC);label(r,y,val,BOLD,tint,1);
        track(l+5,y+21,w-10,a,tint);y+=gap;
    };
    auto& q=cfg.l;
    if(cfg.tab==0){
        slide(L"Viscosity at 20 °C",VISC,fmt(L"%.4g mPa·s",q.mu));
        slide(L"Density",DENSITY,fmt(L"%.1f kg/m³",q.rho));
        slide(L"Flow index  n",INDEX,fmt(L"%.2f",q.n));
        slide(L"Heat sensitivity",SENSITIVITY,fmt(L"%.2f×",q.slope),warm);
        slide(L"Gravity",GRAVITY,fmt(L"%.2f m/s²",cfg.g),lavender);
        if(cfg.scene==0||cfg.scene==2||cfg.scene==3)
            slide(cfg.scene==3?L"Lid speed":L"Jet speed",DRIVE,fmt(L"%.1f cm/s",cfg.speed*100),blue);
        else slide(L"Dye diffusion",DIFF,fmt(L"%.3f mm²/s",cfg.diff),blue);
        switchBox(l,y+1,L"Heat changes viscosity",VARIABLE,cfg.variable);
        y+=32;
        label(l,y,q.n<.999?L"Fast stirring thins this liquid.":q.n>1.001?L"Fast stirring thickens this liquid.":L"Stirring alone leaves viscosity unchanged.",SMALL,muted);
        y+=22;rect(l,y,w,1,border);
        curve(l,y+27,w);
    }else if(cfg.tab==1){
        slide(L"Reference temperature",BASE,fmt(L"%.0f °C",cfg.base));
        slide(L"Heat brush / heater",HOT,fmt(L"%.0f °C",cfg.hot),warm);
        slide(L"Cool brush / cooler",COLD,fmt(L"%.0f °C",cfg.cold),blue);
        slide(L"Conductivity",KCOND,fmt(L"%.2f W/(m·K)",q.k));
        slide(L"Heat capacity",CAPACITY,fmt(L"%.0f J/(kg·K)",q.cp));
        slide(L"Expansion  β",EXPAND,fmt(L"%.0f × 10⁻⁶ /K",q.beta*1.e6));
        slide(L"Dye diffusion",DIFF,fmt(L"%.3f mm²/s",cfg.diff),blue);
        button(l,y-5,w,36,L"Set whole tank to reference",UNIFORM);
        y+=61;
        label(l,y,L"Thermal diffusivity",NORMAL);label(r,y,fmt(L"%.3f mm²/s",1.e6*q.k/q.cp/q.rho),BOLD,cyan,1);
        y+=32;label(l,y,L"Hot liquid rises when gravity and",NORMAL,muted);
        label(l,y+22,L"expansion are above zero.",NORMAL,muted);
    }else{
        auto pt=sim.at(cfg.px,cfg.py);auto& f=sim.stats;
        auto read=[&](Text key,Text value){
            label(l,y,key,NORMAL,muted);label(r,y,value,BOLD,paper,1);y+=32;
        };
        label(l,y,L"TANK AVERAGES",SMALL,cyan,0,1.3);y+=34;
        read(L"Temperature",fmt(L"%.2f °C",f.meanT));
        read(L"Min / max",fmt(L"%.1f / %.1f °C",f.minT,f.maxT));
        read(L"RMS speed",fmt(L"%.2f cm/s",100*f.rms));
        read(L"Peak speed",fmt(L"%.2f cm/s",100*f.peak));
        read(L"Kinetic energy per kg",fmt(L"%.3f mJ/kg",500*sq(f.rms)));
        read(L"RMS divergence",sci(f.div)+L" s⁻¹");
        y+=7;rect(l,y-14,w,1,border);
        label(l,y+8,L"PROBE  P",SMALL,cyan,0,1.3);y+=42;
        if(pt.blocked)read(L"Solid wall",L"Move probe");
        else{
            read(L"Pressure",fmt(L"%+.3f Pa",pt.pressure));
            read(L"Vorticity",fmt(L"%+.2f s⁻¹",pt.curl));
            read(L"Shear rate",fmt(L"%.2f s⁻¹",pt.shear));
            read(L"Viscous heating",fmt(L"%.3g W/m³",pt.mu*sq(pt.shear)));
            read(L"Kinematic viscosity",fmt(L"%.3g mm²/s",pt.mu*1.e6/q.rho));
            read(L"Reynolds number",fmt(L"%.1f",q.rho*pt.speed()*.18/pt.mu));
            read(L"Prandtl number",fmt(L"%.2f",pt.mu*q.cp/q.k));
        }
    }
    y=H-99;rect(l,y,w,1,border);
    if(cfg.scene!=4)switchBox(l,y+26,cfg.scene==1?L"Heaters":cfg.scene==3?L"Lid":L"Jets",FORCE,cfg.forced);
    else label(l,y+26,L"Manual",BOLD,muted);
    switchBox(l+w*.35,y+26,L"Arrows",ARROWS,cfg.arrows);
    switchBox(l+w*.7,y+26,L"Grid",GRID,cfg.grid);
    switchBox(l,y+66,L"Streamlines",STREAKS,cfg.streaks);
    button(r-137,y+48,137,34,L"Export CSV",EXPORT);
}
