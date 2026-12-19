#pragma once
#include "Panel.h"
void readouts(){
    double y=bottom+65;
    rect(left,y,tw,1,border);
    auto p=sim.at(cfg.px,cfg.py);
    double w=tw*.158;
    double x=left;
    label(x,y+23,fmt(L"PROBE  P    (%.1f, %.1f) cm",p.x*100,p.y*100),SMALL,cyan,0,.87);
    label(x+4*w-18,y+23,L"Right-click to move",SMALL,muted,1);
    double end=left+tw;
    const wchar_t* names[]={L"Temperature",L"Speed",L"Viscosity",L"Fluidity"};
    auto number=[](int i,const Probe& j){
        return i==0?j.temp:i==1?j.speed()*100:i==2?j.mu*1000:j.fluidity();
    };
    const wchar_t* units[]={L"°C",L"cm/s",L"mPa·s",L"(Pa·s)⁻¹"};
    Color colours[]={warm,blue,cyan,lavender};
    for(int i=0;i<4;i++){
        bool hi=control(x,y+43,w-9,65,HISTORY,i);
        if(hi||metric==i)box(x,y+43,w-9,65,7,hi?0x1B2A3E:slate);
        if(i==metric)rect(x,y+51,3,49,colours[i]);
        label(x+11,y+59,names[i],NORMAL,i==metric?colours[i]:muted);
        double v=number(i,p);
        Text txt=p.blocked?L"Wall":fmt(v<10&&i==2?L"%.3f":v>=100?L"%.1f":L"%.2f",v);
        label(x+11,y+87,txt,VALUE);
        if(!p.blocked)label(x+17+typeface.measure(VALUE,txt),y+88,units[i],SMALL,muted);
        x+=w;
    }
    x+=20;
    label(x,y+23,Text(names[metric])+L" at P",BOLD,colours[metric]);
    label(end,y+23,L"Last 6 seconds",SMALL,muted,1);
    double t0=sim.seconds()-6,lo=1.e30,hi=-1.e30;
    auto& history=sim.history;
    size_t start=history.size()>150?history.size()-150:0;
    for(size_t k=start;k<history.size();k++){
        auto& h=history[k];
        if(h.t<t0||h.blocked)continue;
        double value=number(metric,h);
        lo=std::min(lo,value);hi=std::max(hi,value);
    }
    if(lo>hi){lo=0;hi=1;}
    double extra=std::max(hi>=100?1.:.02,(hi-lo)*.08);
    lo-=extra;hi+=extra;
    x+=54;
    for(int i=0;i<=2;i++){
        double yy=y+48+i*28;
        line(x,yy,end,yy,border,1.);
        if(i!=1)label(x-8,yy,fmt(hi>100?L"%.0f":L"%.2f",i==0?hi:lo),SMALL,muted,1);
    }
    for(int i=0;i<=6;i++)line(x+(end-x)*i/6.,y+48,x+(end-x)*i/6.,y+104,border,1.,.68);
    width(2.1);color(colours[metric]);glBegin(GL_LINE_STRIP);
    for(size_t k=start;k<history.size();k++){
        auto& h=history[k];
        if(h.t<t0)continue;
        if(h.blocked){glEnd();glBegin(GL_LINE_STRIP);continue;}
        double u=unit((h.t-t0)/6.);
        glVertex2d(x+(end-x)*u,y+104-56*unit((number(metric,h)-lo)/(hi-lo)));
    }
    glEnd();
    if(!p.blocked)disk(end-1,y+104-56*unit((number(metric,p)-lo)/(hi-lo)),3.8,colours[metric]);
}
void showEquations(double x,double y){
    label(x,y,L"Equations at probe P",TITLE);
    auto p=sim.at(cfg.px,cfg.py);
    if(p.blocked){label(x,y+80,L"P is in a wall. Right-click in the liquid to move it.",VALUE);return;}
    auto& q=cfg.l;
    label(x,y+49,fmt(L"T = %.2f °C       Speed = %.3f cm/s       Shear rate = %.2f s⁻¹       n = %.2f",p.temp,100*p.speed(),p.shear,q.n),VALUE,muted);
    auto row=[&](int i,Text title,Text formula,Text value,Color col){
        double t=y+103+77*i;
        rect(x,t-22,930,1,border);
        label(x,t,title,BOLD,col);
        label(x,t+28,formula,NORMAL,paper);
        label(x+930,t+23,value,VALUE,col,1);
    };
    double mu0=cfg.mu(p.temp);
    row(0,L"Viscosity at rest",L"μ at 20 °C × temperature factor",fmt(L"%.4g mPa·s",mu0*1000),warm);
    row(1,L"Viscosity in motion",L"Before limits, multiply by (1 + (0.4 × shear rate)²) ^ ((n − 1) / 2)",fmt(L"%.4g mPa·s",p.mu*1000),cyan);
    row(2,L"Fluidity",L"φ = 1 / μ     using μ in Pa·s",fmt(L"%.4g (Pa·s)⁻¹",p.fluidity()),lavender);
    row(3,L"Spread of momentum",L"ν = μ / ρ",fmt(L"%.4g mm²/s",1.e6*p.mu/q.rho),cyan);
    row(4,L"Spread of heat",L"α = conductivity / (density × heat capacity)",fmt(L"%.4g mm²/s",1.e6*q.k/q.rho/q.cp),warm);
    row(5,L"Upward acceleration from heat",L"Gravity × expansion coefficient × (T − reference temperature)",
        fmt(L"%+.4g m/s²",cfg.g*q.beta*(p.temp-cfg.base)),blue);
    row(6,L"Heat from friction",L"μ × shear rate²",fmt(L"%.5g W/m³",p.mu*sq(p.shear)),warm);
}
void showGuide(){
    targets.clear();
    rect(0,0,W,H,0x030811,.85);
    double x=W/2-510,y=H/2-346;
    box(x,y,1020,692,16,0x0F1A2A);
    box(x,y,1020,692,16,0x364E63,1,true);
    button(x+735,y+30,128,39,equations?L"Controls":L"Equations",EQUATIONS);
    button(x+876,y+30,108,39,L"Close",HELP);
    x+=41;y+=51;
    if(equations){showEquations(x,y);return;}
    label(x,y,L"How to read the tank",TITLE);
    label(x,y+46,L"32 × 18 cm     ·     512 × 288 cells     ·     320 steps per simulated second     ·     Closed, full tank",BOLD,muted);
    auto row=[&](int j,Color col,Text title,Text a,Text b){
        double h=y+104+j*100;
        disk(x+16,h+4,16,col,.15);label(x+16,h+3,fmt(L"%d",j+1),BOLD,col,.5);
        label(x+53,h,title,VALUE,col);label(x+53,h+27,a,NORMAL);label(x+53,h+50,b,NORMAL,0xBDD2E8);
    };
    row(0,cyan,L"Stir, colour and measure",L"Drag inside the liquid. Heat and Cool pull a patch toward the temperatures on the Heat tab.",
        L"Right-click to place P. Select a reading under the tank to graph it. Export CSV saves the probe history.");
    row(1,warm,L"See heat change the flow",L"Choose Convection. Warm liquid rises and cooler liquid sinks. Switch to Viscosity and then Fluidity.",
        L"Fluidity equals 1 divided by viscosity in Pa·s. A patch that flows more easily has higher fluidity.");
    row(2,blue,L"Test a thicker liquid",L"Choose Moving lid. Compare Water with Syrup. Use Reset to start each run from rest with the same settings.",
        L"An index below 1 makes stirring lower viscosity. Above 1 it raises viscosity. At 1 only temperature matters.");
    row(3,lavender,L"Read the maps",L"Pressure is relative to the tank average. Positive vorticity means anticlockwise rotation. Arrows show direction.",
        L"Streamlines show the current flow. Grid lines are 2 cm apart. The viscosity and fluidity colour scales are logarithmic.");
    rect(x,y+501,932,1,border);
    label(x,y+534,L"Space   Play / pause       R   Reset       N   Step       1 to 5   Scenes       F11   Full screen       H   Guide",BOLD);
    label(x,y+572,L"Compare splits the tank. Right-click a map name for the right half. Drag the divider. Scroll to resize a brush.",NORMAL,muted);
    label(x,y+605,L"E saves the history of P. Shift + E saves the whole tank as a CSV file in the exports folder.",NORMAL,muted);
}
void render(){
    glClearColor(.030f,.051f,.088f,1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    flatView();typeface.generate();
    targets.clear();
    control(left,top,tw,th,TANK);
    if(compareField>=0)control(left+tw*split-14,top,28,th,DIVIDER);
    drawField(left,top,tw,th);
    overlays();headerBar();mapBar();panel();tools();readouts();
    if(guide)showGuide();
    if(GetTickCount64()<until){
        double size=typeface.measure(BOLD,toast)+48;
        box(left+(tw-size)/2,top+20,size,44,8,0x173544,.97);
        label(left+tw/2,top+41,toast,BOLD,paper,.5);
    }
}
void saveCSV(const fs::path& name){
    std::ofstream file(name);
    file<<"time_s,x_m,y_m,wall,temp_C,u_m_s,v_m_s,speed_m_s,mu_Pa_s,fluidity_per_Pa_s,gauge_Pa,vorticity_per_s,shear_per_s\n";
    file<<std::setprecision(10);
    for(auto& p:sim.history){
        file<<p.t<<','<<p.x<<','<<p.y<<','<<int(p.blocked)<<',';
        if(p.blocked)file<<",,,,,,,,\n";
        else file<<p.temp<<','<<p.u<<','<<p.v<<','<<p.speed()<<','<<p.mu<<','<<p.fluidity()<<','
                 <<p.pressure<<','<<p.curl<<','<<p.shear<<'\n';
    }
    file.close();check(bool(file),"Could not save probe CSV.");
}
void saveGrid(const fs::path& name){
    std::ofstream file(name);
    file<<"time_s,x_m,y_m,wall,temp_C,u_m_s,v_m_s,speed_m_s,mu_Pa_s,fluidity_per_Pa_s,gauge_Pa,vorticity_per_s,shear_per_s,density_kg_m3,heat_W_m3,dye_r,dye_g,dye_b,div_per_s\n";
    char row[512];
    for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
        Probe p=sim.at((x+.5)/nx,(y+.5)/ny);
        auto d=sim.inkField[x+y*nx];
        double rho=cfg.l.rho*(1.-cfg.l.beta*(p.temp-cfg.base));
        int n;
        if(p.blocked)n=sprintf_s(row,"%.9g,%.9g,%.9g,1,,,,,,,,,,,,,,,\n",p.t,p.x,p.y);
        else n=sprintf_s(row,"%.9g,%.9g,%.9g,0,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
            p.t,p.x,p.y,p.temp,p.u,p.v,p.speed(),p.mu,p.fluidity(),p.pressure,p.curl,p.shear,
            rho,p.mu*sq(p.shear),d.x,d.y,d.z,d.w);
        file.write(row,n);
    }
    file.close();check(bool(file),"Could not save tank CSV.");
}
fs::path project;
void exportHistory(bool full=false){
    try{
        auto folder=project/L"exports";fs::create_directories(folder);
        SYSTEMTIME t{};GetLocalTime(&t);
        auto file=fmt(L"%ls-%04d%02d%02d-%02d%02d%02d-%03d.csv",full?L"Tank":L"Probe",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
        sim.observe();if(full)saveGrid(folder/file);else saveCSV(folder/file);
        note(L"Saved to exports / "+file);
    }catch(const std::exception&){note(L"Could not write the exports folder");}
}
bool refresh=false;
void activate(Action act,int index=0){
    switch(act){
    case SCALE3D:in3D=true;break;
    case PLAY:cfg.paused=!cfg.paused;break;
    case RESET:sim.reset();refresh=true;break;
    case STEP:cfg.paused=true;sim.step();refresh=true;break;
    case HELP:guide=!guide;equations=false;break;
    case EQUATIONS:equations=!equations;break;
    case COMPARE:
        if(compareField>=0)compareField=-1;
        else {chooseComparison(1);note(L"Right-click a map name to change the right side");}
        break;
    case SPEED:cfg.rate=(cfg.rate+1)%4;break;
    case SCENE:cfg.pick(index);sim.reset();refresh=true;metric=0;compareField=-1;break;
    case MAP:if(compareField==index)compareField=cfg.field;cfg.field=index;break;
    case TAB:cfg.tab=index;break;
    case PRESET:cfg.preset=index;cfg.l=liquids[index];sim.dirty=true;refresh=true;break;
    case VARIABLE:cfg.variable=!cfg.variable;sim.dirty=true;refresh=true;break;
    case FORCE:cfg.forced=!cfg.forced;break;
    case STREAKS:cfg.streaks=!cfg.streaks;break;
    case ARROWS:cfg.arrows=!cfg.arrows;break;
    case GRID:cfg.grid=!cfg.grid;break;
    case UNIFORM:sim.doPass(14);sim.dirty=true;refresh=true;break;
    case CLEAR:sim.doPass(12);sim.dirty=true;refresh=true;break;
    case COLOUR:cfg.shade=index;cfg.tool=1;break;
    case TOOL:cfg.tool=index;break;
    case HISTORY:metric=index;break;
    case EXPORT:exportHistory((GetKeyState(VK_SHIFT)&0x8000)!=0);break;
    default:break;
    }
}
void moveProbe(double x,double y){
    cfg.px=std::clamp(x,.5/nx,1.-.5/nx);cfg.py=std::clamp(y,.5/ny,1.-.5/ny);
    sim.history.clear();refresh=true;
}
void adjust(double x,double y){
    if(drag.action==DIVIDER){split=std::clamp((x-left)/tw,.34,.66);return;}
    if(drag.action==TANK){
        double u=unit((x-left)/tw),v=unit((bottom-y)/th);
        if(cfg.tool==6){moveProbe(u,v);return;}
        double u0=unit((mx-left)/tw),v0=unit((bottom-my)/th);
        double du=(u-u0)*.32,dv=(v-v0)*.18;
        double scale=std::min(55.,.29/std::max(1.e-8,hypot(du,dv)));
        if(cfg.tool!=0||du||dv)sim.brush(cfg.tool,u,v,u0,v0,du*scale,dv*scale);
        refresh=true;
    }else if((drag.action>=VISC&&drag.action<=COLD)||drag.action==BRUSH){
        setting(drag.action).change(unit((x-drag.x)/drag.w));
        if(drag.action==VISC||drag.action==DENSITY||drag.action==INDEX||drag.action==SENSITIVITY||
            drag.action==KCOND||drag.action==CAPACITY||drag.action==EXPAND)cfg.preset=-1;
        sim.dirty=true;refresh=true;
    }
}
LRESULT CALLBACK events(HWND win,UINT message,WPARAM key,LPARAM data){
    switch(message){
    case WM_CLOSE:running=false;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(data)->ptMinTrackSize={1050,700};return 0;
    case WM_LBUTTONDOWN:{
        SetCapture(win);
        mx=GET_X_LPARAM(data)/pixel;my=GET_Y_LPARAM(data)/pixel;
        drag=hit(mx,my);
        activate(drag.action,drag.choice);
        adjust(mx,my);return 0;
    }
    case WM_RBUTTONDOWN:{
        double x=GET_X_LPARAM(data)/pixel,y=GET_Y_LPARAM(data)/pixel;
        Target t=hit(x,y);
        if(t.action==TANK||t.action==DIVIDER)moveProbe((x-left)/tw,(bottom-y)/th);
        else if(t.action==MAP)chooseComparison(t.choice);
        return 0;
    }
    case WM_LBUTTONUP:ReleaseCapture();drag={};return 0;
    case WM_CAPTURECHANGED:drag={};return 0;
    case WM_MOUSELEAVE:mx=my=-100;return 0;
    case WM_MOUSEMOVE:{
        double x=GET_X_LPARAM(data)/pixel,y=GET_Y_LPARAM(data)/pixel;
        if(drag.action!=NONE)adjust(x,y);
        mx=x;my=y;
        TRACKMOUSEEVENT tr{sizeof(TRACKMOUSEEVENT),TME_LEAVE,win,0};
        TrackMouseEvent(&tr);return 0;
    }
    case WM_MOUSEWHEEL:
        if(!guide)cfg.radius=std::clamp(cfg.radius+2.*GET_WHEEL_DELTA_WPARAM(key)/120.,3.,60.);
        return 0;
    case WM_SETCURSOR:
        if(LOWORD(data)==HTCLIENT){
            auto a=hit(mx,my).action;
            SetCursor(LoadCursor(nullptr,a==NONE?IDC_ARROW:a==TANK?IDC_CROSS:a==DIVIDER?IDC_SIZEWE:IDC_HAND));return TRUE;
        }
        break;
    case WM_KEYDOWN:
        if(key!='N'&&(data&(1L<<30)))return 0;
        if(guide){if(key=='H'||key==VK_ESCAPE)guide=false;return 0;}
        if(key>='1'&&key<='5'){activate(SCENE,int(key-'1'));return 0;}
        switch(key){
        case VK_TAB:activate(SCALE3D);break;
        case VK_SPACE:activate(PLAY);break;
        case 'R':activate(RESET);break;
        case 'N':activate(STEP);break;
        case 'H':activate(HELP);break;
        case 'G':activate(GRID);break;
        case 'A':activate(ARROWS);break;
        case 'F':activate(FORCE);break;
        case 'S':activate(STREAKS);break;
        case 'E':activate(EXPORT);break;
        case 'C':activate(COMPARE);break;
        case VK_F11:toggleScreen(win);break;
        case VK_ESCAPE:if(fullscreen)toggleScreen(win);else running=false;break;
        }
        return 0;
    }
    return DefWindowProcW(win,message,key,data);
}
