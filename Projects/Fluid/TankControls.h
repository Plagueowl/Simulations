#pragma once
#include "Aquarium.h"
namespace water {
bool demo=true,twoReady=false;
void export3(const fs::path& path){
    std::ofstream out(path);
    out<<"time_s,crest_m,trough_m,temperature_C,hottest_C,evaporated_kg,peak_m_s,last_object_y_m,submerged_fraction,spray_parcels\n";
    out<<std::setprecision(9);
    for(auto& q:pool.history)out<<q.time<<','<<q.crest*cell<<','<<q.trough*cell<<','<<q.temp<<','
        <<q.peakTemp<<','<<q.steam<<','<<q.speed<<','<<q.objectY*cell<<','<<q.immersion<<','<<q.drops<<'\n';
    out.close();check(bool(out),"Unable to save 3D readings");
}
void guide3(){
    targets.clear();rect(0,0,W,H,0x020812,.87);
    double x=W/2-502,y=H/2-340;
    box(x,y,1004,680,15,0x0D1929);box(x,y,1004,680,15,0x405369,1,true);
    button(x+861,y+31,103,38,L"Close",HELP);
    x+=39;y+=50;
    label(x,y,L"Experiments in the 3D tank",TITLE);
    label(x,y+46,L"Drag to rotate     ·     Scroll to zoom     ·     Click the water to use the selected tool",BOLD,muted);
    auto row=[&](int i,Color col,Text title,Text a,Text b){
        double yy=y+104+96*i;
        disk(x+15,yy+5,16,col,.15);
        label(x+15,yy+4,fmt(L"%d",i+1),BOLD,col,.5);
        label(x+50,yy,title,VALUE,col);label(x+50,yy+27,a,NORMAL);
        label(x+50,yy+51,b,NORMAL,muted);
    };
    row(0,warm,L"Impact and buoyancy",L"Choose a ball or cube and a material. Drop now releases it above the centre. Click to aim elsewhere.",
        L"Try wood and steel at the same size. Compare the buoyant force with the weight under Readings.");
    row(1,cyan,L"Surface waves",L"Select Ripple and click several spots. Watch the waves reflect and overlap. Waves starts a moving current.",
        L"Wave height measures crest to trough. The plot shows both heights above the bottom in cm.");
    row(2,blue,L"Splashes",L"Raise the drop height, then press R in Drop test. Space pauses the action and N advances 2 ms.",
        L"Spray counts isolated water parcels above the surface. A visible droplet may contain several parcels.");
    row(3,amber,L"Boiling at normal pressure",L"Boiling starts at 100 °C with the heater on. Evaporation uses heat. The bubbles stir the water.",
        L"Heat lets you set a cooler temperature. The heater takes time to warm the whole tank.");
    rect(x,y+486,926,1,border);
    label(x,y+520,L"1 to 4   Presets     D   Drop     B   Heat to boiling     R   Reset     Tab   2D / 3D     H   Guide     F11   Full screen",BOLD);
    label(x,y+562,L"The water moves in three dimensions. The bubble plumes, fine spray and forces on objects are estimates.",NORMAL,muted);
    label(x,y+588,L"Clear removes objects. Reset also refills the tank. The two labs keep separate settings and histories.",NORMAL,muted);
}
void show(){
    render3();
    if(demo)label(tx+tw3/2,ty+26,L"Drop replay   ·   Click to take control",SMALL,cyan,.5);
    if(help3)guide3();
    if(GetTickCount64()<until){
        double size=typeface.measure(BOLD,toast)+48;
        box(tx+(tw3-size)/2,ty+44,size,43,8,0x173544,.97);
        label(tx+tw3/2,ty+65,toast,BOLD,paper,.5);
    }
}
void switchLab(bool next){
    in3D=next;drag={};guide=false;help3=false;until=0;
    if(in3D){
        pool.bind(true);
    }else{
        pool.bind(false);
        if(!twoReady){cfg.pick(0);sim.reset();sim.observe();sim.advance(1648);sim.observe();twoReady=true;}
    }
}
void dropAt(double x,double z){
    pool.aimX=x;pool.aimZ=z;
    if(!pool.release())note(pool.items.size()>=maxBodies?L"Tank full. Clear the objects to add more.":L"Choose another drop point");
    else pool.paused=false;
}
void perform(Action act,int which=0){
    demo=false;
    switch(act){
    case SCALE3D:switchLab(false);break;
    case PRESET3:pool.choose(which);pane=which==2?1:0;mode=which==1?1:0;break;
    case PLAY:pool.paused=!pool.paused;break;
    case STEP:pool.paused=true;pool.step();break;
    case RESET:pool.reset();pool.paused=false;break;
    case HELP:help3=!help3;break;
    case SPEED:pool.rate=(pool.rate+1)%4;break;
    case MAP:pool.field=which;break;
    case SHAPE3:pool.cube=which==1;break;
    case MAT3:pool.material=which;pool.density=densities[which];break;
    case TAB3:pane=which;break;
    case MODE3:mode=which;break;
    case DROP3:dropAt(32,20);break;
    case CLEAR3:pool.items.clear();break;
    case HEATER3:pool.heater=!pool.heater;break;
    case WAVE3:pool.wavemaker=!pool.wavemaker;break;
    case BOIL3:pool.temperature(100);pool.heater=true;pool.paused=false;pane=1;break;
    case RIPPLE3:pool.ripple(32,20);pool.paused=false;break;
    case HOME3:pool.zoom=1;pool.yaw=.39;pool.pitch=.40;break;
    case EXPORT3:{
        try{
            fs::path folder=project/L"exports";fs::create_directories(folder);
            Text file=fmt(L"Water3D-%llu.csv",GetTickCount64());
            if(pool.history.empty()||pool.history.back().time!=pool.time())pool.record();
            export3(folder/file);note(L"Saved to exports / "+file);
        }catch(const std::exception&){note(L"Unable to write to exports");}
        break;
    }
    default:break;
    }
}
void move3(double x,double y){
    if(drag.action==AIM3){
        if(hypot(x-downX,y-downY)>4)turning=true;
        if(turning){
            pool.yaw+=(x-mx)*.008;
            pool.pitch=std::clamp(pool.pitch+(y-my)*.006,.135,1.49);
        }
    }else if(drag.action==RADIUS3||drag.action==HEIGHT3||drag.action==DENSITY3||
        (drag.action>=POWER3&&drag.action<=FORCE3)){
        Slider s=slider3(drag.action);
        double prev=s.ref;
        s.change(unit((x-drag.x)/drag.w));
        if(drag.action==TEMP3)pool.temperature(pool.base);
        if(drag.action==LEVEL3&&prev!=s.ref)pool.reset();
        if(drag.action==DENSITY3){
            pool.material=pool.density<800?0:pool.density<1400?1:pool.density<4000?2:3;
        }
    }
}
LRESULT CALLBACK messages(HWND win,UINT message,WPARAM key,LPARAM data){
    if(!in3D){
        LRESULT result=events(win,message,key,data);
        if(in3D)switchLab(true);
        return result;
    }
    switch(message){
    case WM_CLOSE:running=false;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(data)->ptMinTrackSize={1050,700};return 0;
    case WM_LBUTTONDOWN:{
        SetCapture(win);turning=false;
        mx=downX=GET_X_LPARAM(data)/pixel;my=downY=GET_Y_LPARAM(data)/pixel;
        drag=hit(mx,my);perform(drag.action,drag.choice);
        move3(mx,my);return 0;
    }
    case WM_LBUTTONUP:{
        if(drag.action==AIM3&&!turning){
            V p=Camera().waterPoint(downX,downY);
            if(p.x<0||p.z<0||p.x>64||p.z>40)note(L"Click inside the water surface");
            else if(mode==0)dropAt(p.x,p.z);
            else{pool.ripple(p.x,p.z);pool.paused=false;}
        }
        ReleaseCapture();turning=false;drag={};return 0;
    }
    case WM_CAPTURECHANGED:drag={};turning=false;return 0;
    case WM_MOUSELEAVE:mx=my=-100;return 0;
    case WM_MOUSEMOVE:{
        double x=GET_X_LPARAM(data)/pixel,y=GET_Y_LPARAM(data)/pixel;
        if(drag.action!=NONE)move3(x,y);
        mx=x;my=y;
        TRACKMOUSEEVENT tr{sizeof(TRACKMOUSEEVENT),TME_LEAVE,win,0};TrackMouseEvent(&tr);return 0;
    }
    case WM_MOUSEWHEEL:
        if(!help3){demo=false;pool.zoom=std::clamp(pool.zoom*pow(1.12,GET_WHEEL_DELTA_WPARAM(key)/120.),.56,2.6);}
        return 0;
    case WM_SETCURSOR:
        if(LOWORD(data)==HTCLIENT){
            auto a=hit(mx,my).action;
            SetCursor(LoadCursor(nullptr,turning?IDC_SIZEALL:a==NONE?IDC_ARROW:a==AIM3?IDC_CROSS:IDC_HAND));return TRUE;
        }
        break;
    case WM_KEYDOWN:
        if(key!='N'&&(data&(1L<<30)))return 0;
        if(help3){if(key=='H'||key==VK_ESCAPE)help3=false;return 0;}
        if(key>='1'&&key<='4'){perform(PRESET3,int(key-'1'));return 0;}
        switch(key){
        case VK_SPACE:perform(PLAY);break;
        case VK_TAB:perform(SCALE3D);break;
        case 'D':perform(DROP3);break;
        case 'R':perform(RESET);break;
        case 'N':perform(STEP);break;
        case 'B':perform(BOIL3);break;
        case 'E':perform(EXPORT3);break;
        case 'H':perform(HELP);break;
        case VK_HOME:perform(HOME3);break;
        case VK_F11:toggleScreen(win);break;
        case VK_ESCAPE:if(fullscreen)toggleScreen(win);else running=false;break;
        }
        return 0;
    }
    return DefWindowProcW(win,message,key,data);
}
}
