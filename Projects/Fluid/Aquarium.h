#pragma once
#include "Tank.h"
#include "Panel.h"

namespace water {
double tx=0,ty=0,tw3=0,th3=0;
int pane=0,mode=0;
bool help3=false;
double downX=0,downY=0;
bool turning=false;
const wchar_t* materials[]={L"Wood",L"Rubber",L"Stone",L"Steel"};
constexpr double densities[]={550,925,2500,7850};
const wchar_t* setups[]={L"Drop test",L"Waves",L"Boiling",L"Still water"};
const wchar_t* maps[]={L"Water",L"Temperature",L"Speed",L"Height"};
struct Camera {
    V eye,right,up,focus;
    double zoom;
    Camera(){
        double y=pool.yaw,p=pool.pitch;
        eye={sin(y)*cos(p),sin(p),cos(y)*cos(p)};
        right={cos(y),0.,-sin(y)};up={-sin(y)*sin(p),cos(p),-cos(y)*sin(p)};
        focus={32,17,20};
        double vertical=(18.6*cos(p)+(33.*abs(sin(y))+21.*abs(cos(y)))*sin(p));
        zoom=std::min(tw3/85.,.465*th3/vertical)*pool.zoom;
    }
    V project(V a)const{
        V d=a-focus;
        return {tx+tw3/2+right.dot(d)*zoom,ty+th3/2-up.dot(d)*zoom,d.dot(eye)};
    }
    V waterPoint(double x,double y)const{
        V p=focus+right*((x-tx-tw3*.5)/zoom)+up*((ty+th3*.5-y)/zoom);
        return p+eye*((pool.height()-p.y)/eye.y);
    }
};
void draw3D(){
    Camera cam;
    int x=int(round(tx*pixel)),y=windowH-int(round((ty+th3)*pixel));
    int w=int(round(tw3*pixel)),h=int(round(th3*pixel));
    pool.prepare();
    glViewport(x,y,w,h);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);gpu.active(0x84C0);
    glBindTexture(0x806F,pool.volume);
    Program& p=pool.view;gpu.use(p.pg);
    p.v(gpu.uniform(p.pg,"rect"),x,y,w,h);
    p.v(gpu.uniform(p.pg,"eye"),cam.eye.x,cam.eye.y,cam.eye.z,cam.zoom*pixel);
    p.v(gpu.uniform(p.pg,"rightV"),cam.right.x,cam.right.y,cam.right.z,0);
    p.v(gpu.uniform(p.pg,"up"),cam.up.x,cam.up.y,cam.up.z,cam.focus.y);
    p.v(gpu.uniform(p.pg,"lighting"),pool.heater?pool.power:0.,pool.height(),31.,pool.time());
    V cursor=cam.waterPoint(mx,my);
    bool on=mx>tx&&my>ty&&mx<tx+tw3&&my<ty+th3&&!help3&&!turning;
    p.v(gpu.uniform(p.pg,"tool"),cursor.x,cursor.z,mode==0?pool.radius:4.,on);
    gpu.integer(gpu.uniform(p.pg,"number"),int(pool.items.size()));
    gpu.integer(gpu.uniform(p.pg,"field"),pool.field);
    glRectd(-1,-1,1,1);gpu.use(0);flatView();
    glEnable(GL_SCISSOR_TEST);glScissor(x,y,w,h);
    // These soft sprites mark bubble parcels and condensate above the surface.
    for(auto& a:pool.sparks){
        auto pos=cam.project(a.p);
        bool hidden=false;
        for(auto& ob:pool.items){
            auto q=cam.project(ob.pos);
            if(q.z>pos.z&&hypot(pos.x-q.x,pos.y-q.y)<ob.r*cam.zoom){hidden=true;break;}
        }
        if(hidden)continue;
        if(a.kind==0){
            double r=std::max(.9,cam.zoom*a.radius*(.32+.67*unit(a.age*2.2)));
            double opacity=unit(a.p.y/pool.height());
            disk(pos.x,pos.y,r,0x003859,.34);
            disk(pos.x,pos.y,r,0xADFAFF,.23+.55*opacity,true,1.);
            disk(pos.x-.33*r,pos.y-.4*r,.28*r,0xFFFFFF,.5+.48*opacity);
        }else{
            double u=unit(a.age/a.lifetime);
            double r=(.6+4.7*u)*cam.zoom;
            double alpha=.088*unit(a.age*8.)*(1.-u);
            glBegin(GL_TRIANGLE_FAN);
            color(0xE1F8FF,alpha);glVertex2d(pos.x,pos.y);
            color(0xB7DFEF,0.);
            for(int j=0;j<=18;j++)glVertex2d(pos.x+r*cos(tau*j/18),pos.y+r*sin(tau*j/18));
            glEnd();
        }
    }
    glDisable(GL_SCISSOR_TEST);
}
void header3(){
    rect(0,0,W,72,ink);rect(0,71,W,1,border);
    for(int k=0;k<3;k++){
        width(3.6);color(k==0?cyan:k==1?0x47BBFD:0x767DFF);
        glBegin(GL_LINE_STRIP);
        for(int i=0;i<=50;i++){
            double f=i/50.;glVertex2d(26+36*f,27+k*9+4*sin(tau*(f+.18)));
        }
        glEnd();
    }
    label(76,35,L"Fluid",TITLE);label(159,37,L"3D",BRAND,cyan);
    double x=222;
    for(int i=0;i<4;i++){
        double w=typeface.measure(BOLD,setups[i])+50;
        bool hi=control(x,0,w,71,PRESET3,i);
        if(hi)rect(x,1,w,70,slate);
        label(x+w/2,35,setups[i],BOLD,i==pool.scene?cyan:hi?paper:muted,.5);
        if(i==pool.scene)rect(x+9,69,w-18,3,cyan);
        x+=w;
    }
    x=W-507;
    button(x-123,16,113,39,L"2D lab",SCALE3D);
    button(x,16,82,39,L"Guide",HELP);
    button(x+92,16,90,39,L"Reset",RESET);
    button(x+192,16,81,39,fmt(L"%.2g×",playback[pool.rate]),SPEED);
    button(x+283,16,78,39,L"Step",STEP);
    bool hi=control(W-135,16,111,39,PLAY);
    box(W-135,16,111,39,7,hi?0x8AF4DD:cyan);
    if(pool.paused){
        color(ink);glBegin(GL_TRIANGLES);glVertex2d(W-114,28);glVertex2d(W-114,43);glVertex2d(W-103,35.5);glEnd();
    }else{
        rect(W-115,28,4,15,ink);rect(W-108,28,4,15,ink);
    }
    label(W-68,34,pool.paused?L"Play":L"Pause",BOLD,ink,.5);
}
Slider slider3(Action a){
    switch(a){
    case DENSITY3:return {pool.density,250,8400,5};
    case RADIUS3:return {pool.radius,2.5,7.5,.25};
    case HEIGHT3:return {pool.drop,0,18,.5};
    case LEVEL3:return {pool.level,10,23,1};
    case GRAV3:return {pool.gravity,1.,18,.01};
    case VISC3:return {pool.viscosity,1,1000,1,true};
    case POWER3:return {pool.power,.5,20.,.1};
    case TEMP3:return {pool.base,5.,100.,1};
    default:return {pool.amplitude,1.,16.,.5};
    }
}
void panel3(){
    double l=sideX+23,r=W-23,w=r-l,y=102.;
    rect(sideX,72,W-sideX,H-72,low);rect(sideX,72,1,H-72,border);
    label(l,y,L"NEXT OBJECT",SMALL,muted,0,1.65);
    label(r,y,fmt(L"%d / 12 in tank",int(pool.items.size())),SMALL,cyan,1);
    y+=23;
    button(l,y,(w-7)/2,37,L"Ball",SHAPE3,0,!pool.cube);
    button(l+(w+7)/2,y,(w-7)/2,37,L"Cube",SHAPE3,1,pool.cube);
    y+=47;
    for(int i=0;i<4;i++){
        button(l+(w+6)*i/4,y,(w-18)/4,34,materials[i],MAT3,i,abs(pool.density-densities[i])<1.,SMALL);
    }
    y+=62;
    double gap=54+std::max(0.,H-940)*.045;
    auto slider=[&](Action a,Text name,Text val,Color tint=cyan){
        label(l,y,name,NORMAL,0xD4DEEC);label(r,y,val,BOLD,tint,1);
        bool hi=control(l+4,y+8,w-8,24,a);
        double pos=(w-8)*slider3(a).fraction();
        box(l+4,y+18,w-8,4,2,0x26374D);
        if(pos>3)box(l+4,y+18,pos,4,2,tint,.9);
        disk(l+4+pos,y+20,hi||drag.action==a?10:8,tint,.16);
        disk(l+4+pos,y+20,5.5,tint);disk(l+4+pos,y+20,2,paper);
        y+=gap;
    };
    slider(DENSITY3,L"Object density",fmt(L"%.0f kg/m³",pool.density),warm);
    slider(RADIUS3,pool.cube?L"Side length":L"Diameter",fmt(L"%.1f cm",pool.radius*1.2),warm);
    slider(HEIGHT3,L"Release height",fmt(L"%.1f cm",pool.drop*.6),warm);
    double mass=pool.density*pow(pool.radius*cell,3)*(pool.cube?8.:4*pi/3);
    label(l,y-2,fmt(L"Mass   %.1f g",mass*1000),BOLD);
    label(r,y-2,pool.density<rho?L"Floats":L"Sinks",BOLD,pool.density<rho?cyan:warm,1);
    y+=22;
    button(l,y,w*.63-4,42,L"Drop now",DROP3,0,true);
    button(l+w*.63+4,y,w*.37-4,42,L"Clear",CLEAR3);
    y+=83;
    const wchar_t* tabs[]={L"Water",L"Heat",L"Readings"};
    rect(l,y+19,w,1,border);
    for(int i=0;i<3;i++){
        bool hi=control(l+w*i/3,y-19,w/3,38,TAB3,i);
        label(l+w*(i+.5)/3,y,tabs[i],BOLD,i==pane?cyan:hi?paper:muted,.5);
        if(i==pane)rect(l+w*i/3,y+17,w/3,3,cyan);
    }
    y+=49;
    auto row=[&](Text name,Text value,Color tint=paper){
        label(l,y,name,NORMAL,muted);label(r,y,value,BOLD,tint,1);y+=34;
    };
    if(pane==0){
        slider(LEVEL3,L"Fill depth  ·  resets",fmt(L"%.1f cm",pool.level*.6));
        slider(GRAV3,L"Gravity",fmt(L"%.2f m/s²",pool.gravity),lavender);
        slider(VISC3,L"Viscosity at 20 °C",fmt(L"%.4g mPa·s",1.002*pool.viscosity),blue);
        slider(FORCE3,L"Wave strength",fmt(L"%.1f m/s²",pool.amplitude),blue);
        switchBox(l,y,L"Wave maker",WAVE3,pool.wavemaker);
        y+=44;
        button(l,y-14,w,37,L"Send a ripple",RIPPLE3);
    }else if(pane==1){
        slider(TEMP3,L"Set water temperature",fmt(L"%.0f °C",pool.base),warm);
        slider(POWER3,L"Heater power",fmt(L"%.1f kW",pool.power),warm);
        switchBox(l,y,L"Bottom heater",HEATER3,pool.heater);
        y+=30;
        button(l,y,w,37,L"Heat to 100 °C and boil",BOIL3,0,false,BOLD);
        y+=68;
        row(L"Hottest water",fmt(L"%.2f °C",pool.peakT),warm);
        row(L"Evaporated",fmt(L"%.2f g",pool.steam*1000.));
        row(L"Water left",fmt(L"%.3f kg",pool.kg()));
    }else{
        row(L"Water parcels",fmt(L"%d",pool.count));
        row(L"Water left",fmt(L"%.3f kg",pool.kg()));
        row(L"Peak speed",fmt(L"%.2f m/s",pool.maxV));
        row(L"Last entry speed",fmt(L"%.2f m/s",pool.impact),warm);
        row(L"Evaporated",fmt(L"%.2f g",pool.steam*1000));
        if(!pool.items.empty()){
            auto& b=pool.items.back();
            row(L"Last object speed",fmt(L"%.2f m/s",b.vel.len()));
            row(L"Weight",fmt(L"%.2f N",b.mass()*pool.gravity));
            row(L"Buoyant force",fmt(L"%.2f N",b.wet*b.volume()*rho*pool.gravity));
            row(L"Submerged",fmt(L"%.1f%%",100*b.wet),cyan);
        }else label(l,y+8,L"Drop an object to measure it.",NORMAL,muted);
    }
    y=H-77;rect(l,y,w,1,border);
    label(l,y+36,L"38.4 × 24 cm",BOLD,muted);
    button(r-140,y+18,140,38,L"Export CSV",EXPORT3);
}
void footer3(){
    double x=tx,y=ty+th3;
    rect(tx,y,tw3,1,border);
    double w=tw3*.154;
    auto drawNum=[&](Text name,Text number,Color tint){
        label(x+8,y+37,name,NORMAL,muted);
        label(x+8,y+73,number,BRAND,tint);x+=w;
    };
    drawNum(L"Wave height",fmt(L"%.2f cm",(pool.crest-pool.trough)*.6),cyan);
    drawNum(L"Spray parcels",fmt(L"%d",pool.airborne),blue);
    drawNum(L"Mean temp.",fmt(L"%.2f °C",pool.meanT),warm);
    if(!pool.items.empty())drawNum(L"Last object",fmt(L"%.0f%% wet",pool.items.back().wet*100.),paper);
    else drawNum(L"Evaporated",fmt(L"%.2f g",pool.steam*1000.),paper);
    double end=tx+tw3-8;
    label(x,y+27,L"Surface height (cm)",BOLD);label(end,y+27,L"Last 3 seconds",SMALL,muted,1);
    x+=48;
    double high=pool.level+3,lowValue=pool.level-3;
    for(auto it=pool.history.rbegin();it!=pool.history.rend()&&it->time>=pool.time()-3;++it){
        high=std::max(high,it->crest);lowValue=std::min(lowValue,it->trough);
    }
    for(int i=0;i<3;i++){
        double yy=y+54+i*26;
        line(x,yy,end,yy,border);
        if(i!=1)label(x-9,yy,fmt(L"%.1f",.6*(i==0?high:lowValue)),SMALL,muted,1);
    }
    for(int i=0;i<2;i++){
        color(i?blue:cyan);width(2.1);glBegin(GL_LINE_STRIP);
        for(auto it=pool.history.rbegin();it!=pool.history.rend()&&it->time>=pool.time()-3;++it){
            double f=unit((pool.time()-it->time)/3.);
            glVertex2d(end-(end-x)*f,y+54+52*(high-(i?it->trough:it->crest))/(high-lowValue));
        }
        glEnd();
    }
}
void render3(){
    glClearColor(.030f,.051f,.088f,1.f);glClear(GL_COLOR_BUFFER_BIT);
    flatView();typeface.generate();targets.clear();
    tx=23;ty=132;tw3=sideX-46;th3=H-265;
    control(tx,ty,tw3,th3,AIM3);
    draw3D();header3();panel3();footer3();
    double x=tx;
    for(int i=0;i<4;i++){
        double w=typeface.measure(BOLD,maps[i])+36;
        button(x,85,w,34,maps[i],MAP,i,pool.field==i);
        x+=w+7;
    }
    double end=tx+tw3;
    button(end-357,85,110,34,L"Drop here",MODE3,0,mode==0);
    button(end-240,85,100,34,L"Ripple",MODE3,1,mode==1);
    button(end-133,85,133,34,L"Reset view",HOME3);
    box(tx,ty,tw3,th3,0,0x445C76,.7,true);
    disk(tx+23,ty+27,4,pool.paused?amber:cyan);
    label(tx+37,ty+26,fmt(pool.paused?L"Paused   %.3f s":L"Live   %.3f s",pool.time()),BOLD);
    label(end-17,ty+26,L"Drag to orbit    ·    Scroll to zoom",NORMAL,muted,1);
    label(tx+18,ty+th3-22,mode==0?L"Click the water to drop an object":L"Click the water to send a ripple",NORMAL,muted);
    label(end-17,ty+th3-22,pool.field==0?L"Free surface   ·   3D":pool.field==1?L"Cold  0 °C     to     hot  100 °C":pool.field==2?L"Speed   0 to 1.18 m/s":L"Height relative to the fill line",SMALL,muted,1);
}
}
