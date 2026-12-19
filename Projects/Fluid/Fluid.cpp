#include "Tests.h"
#include "Interface.h"
#include "TankTests.h"
#include "TankControls.h"

void uiChecks(){
    cfg.pick(0);sim.reset();sim.observe();render();
    auto click=[](Action a,int choice=0,double f=.5){
        for(auto t:targets)if(t.action==a&&t.choice==choice){
            double x=t.x+t.w*f,y=t.y+.5*t.h;
            drag=hit(x,y);check(drag.action==a&&drag.choice==choice,"Control is covered");
            activate(a,choice);adjust(x,y);drag={};return;
        }
        throw std::runtime_error("Missing control");
    };
    click(PLAY);check(cfg.paused,"Pause control");
    click(STEP);check(sim.steps==1&&cfg.paused,"Single step");
    for(int i=0;i<9;i++){click(MAP,i);sim.observe();render();}
    click(PRESET,3);click(VISC,0,.92);check(cfg.l.mu>300.,"Viscosity slider");
    click(TAB,1);render();click(HOT,0,.93);click(COLD,0,.05);click(UNIFORM);
    check(cfg.hot>80&&cfg.cold<10,"Temperature controls");
    click(TAB,2);render();
    click(SCENE,4);sim.observe();render();
    for(int i:{1,2,3,4,5,6}){click(TOOL,i);mx=left+tw*.5;my=top+th*.5;click(TANK);sim.observe();
        if(i==4)check(sim.at(.5,.5).blocked,"Draw wall");
        if(i==5)check(!sim.at(.5,.5).blocked,"Erase wall");
    }
    click(GRID);click(ARROWS);click(STREAKS);
    click(HELP);render();click(EQUATIONS);render();click(HELP);render();
    click(COMPARE);render();click(DIVIDER);check(compareField>=0,"Split view");
    click(COMPARE);render();
    check(glGetError()==GL_NO_ERROR,"Rendering or interface check");
}
void batchRun(int argc,wchar_t** argv){
    Text action=argv[1];
    if((action==L"tank"||action==L"csv3")&&argc>=3){
        using namespace water;
        pool.init(project/L"build");
        int scene=argc>3?std::clamp(_wtoi(argv[3]),1,4)-1:0;
        pool.choose(scene);pane=scene==2?1:0;
        pool.field=argc>5?std::clamp(_wtoi(argv[5]),0,3):0;
        if(argc>10){pool.material=std::clamp(_wtoi(argv[10]),1,4)-1;
            pool.density=densities[pool.material];pool.cube=argc>11&&_wtoi(argv[11])!=0;pool.reset();}
        if(argc>12)pool.yaw=_wtof(argv[12]);
        if(argc>13)pool.pitch=_wtof(argv[13]);
        int frames=argc>8?std::clamp(_wtoi(argv[8]),1,900):1;
        int jump=argc>9?std::clamp(_wtoi(argv[9]),1,500):5;
        pool.advance(argc>4?int(std::clamp(_wtof(argv[4]),0.,90.)/stepTime+.5):92);
        fs::path dst=argv[2];
        if(action==L"csv3"){
            check(!fs::exists(dst),"CSV file already exists");
            if(pool.history.back().time!=pool.time())pool.record();
            export3(dst);return;
        }
        for(int i=0;i<frames;i++){
            if(i)pool.advance(jump);
            auto file=frames==1?dst:dst.parent_path()/(dst.stem().wstring()+fmt(L"-%04d.bmp",i));
            check(!fs::exists(file),"Capture file already exists");
            render3();saveFrame(file);
        }
        return;
    }
    if(action==L"test3"){
        using namespace water;
        pool.init(project/L"build");
        std::ofstream log;
        if(argc>2){log.open(argv[2]);check(bool(log),"Cannot open test log");}
        std::ostream& out=log.is_open()?static_cast<std::ostream&>(log):std::cout;
        tests(out,argc>3?std::clamp(_wtoi(argv[3]),16,160):20);
        demo=false;in3D=true;
        auto click3=[](Action a,int which=0){
            for(auto t:targets)if(t.action==a&&t.choice==which){
                double x=t.x+t.w*.5,y=t.y+.5*t.h;
                drag=hit(x,y);
                check(drag.action==a&&drag.choice==which,"3D control hidden");
                perform(a,which);move3(x,y);drag={};return;
            }
            throw std::runtime_error("3D control missing");
        };
        show();click3(PLAY);check(pool.paused,"3D pause");int k=pool.ticks;
        click3(STEP);check(pool.ticks==k+1,"3D single step");
        click3(PRESET3,3);show();click3(SHAPE3,1);click3(MAT3,0);
        click3(DROP3);check(pool.items.size()==1&&pool.items[0].cube,"Object settings");
        click3(TAB3,1);show();click3(BOIL3);pool.advance(20);show();
        check(pool.steam>0,"Boil button");click3(HELP);show();click3(HELP);show();
        for(int field=0;field<4;field++){click3(MAP,field);show();}
        click3(TAB3,0);show();click3(VISC3);click3(GRAV3);click3(RIPPLE3);pool.advance(18);show();
        click3(TAB3,2);show();
        Camera camera;V pos=camera.project({21.,pool.height(),15.});
        check((camera.waterPoint(pos.x,pos.y)-V{21.,pool.height(),15.}).len()<1.e-6,"Camera picking");
        int stamp=pool.ticks;
        click3(SCALE3D);render();int oldSteps=sim.steps;
        check(!in3D,"2D lab switch");
        activate(SCALE3D);switchLab(true);show();
        check(pool.ticks==stamp&&pool.items.size()==1&&sim.steps==oldSteps,"Lab state retention");
        check(!glGetError(),"3D interface GL error");
        out<<"3D physics, controls and lab switching passed"<<std::endl;return;
    }
    if(action==L"test"){
        std::ofstream log;
        if(argc>2){log.open(argv[2]);check(bool(log),"Unable to open log");}
        std::ostream& out=log.is_open()?static_cast<std::ostream&>(log):std::cout;
        solverChecks(out,argc>3?std::clamp(_wtoi(argv[3]),1,500):3);
        uiChecks();out<<"Interface checks passed"<<std::endl;return;
    }
    check(argc>2&&(action==L"capture"||action==L"csv"||action==L"grid"),
        "Use test [log], csv, grid or capture FILE [scene 1..5] [seconds] [map 0..8] [width] [height] [frames] [steps] [tab] [liquid] [second map]");
    int scene=argc>3?std::clamp(_wtoi(argv[3]),1,5)-1:0;
    cfg.pick(scene);
    double t=argc>4?std::clamp(_wtof(argv[4]),0.,90.):4.;
    if(argc>5)cfg.field=std::clamp(_wtoi(argv[5]),0,8);
    if(argc>10)cfg.tab=std::clamp(_wtoi(argv[10]),0,2);
    if(argc>11&&_wtoi(argv[11])>0)activate(PRESET,std::clamp(_wtoi(argv[11]),1,4)-1);
    if(argc>12&&_wtoi(argv[12])>=0)chooseComparison(std::clamp(_wtoi(argv[12]),0,8));
    if(argc>13){guide=true;equations=Text(argv[13])==L"equations";}
    sim.reset();sim.observe();sim.advance(int(round(t/dt)));
    sim.observe();
    if(action==L"csv"||action==L"grid"){
        check(!fs::exists(argv[2]),"CSV file already exists");
        if(action==L"grid")saveGrid(argv[2]);else saveCSV(argv[2]);return;
    }
    int frames=argc>8?std::clamp(_wtoi(argv[8]),1,900):1;
    int jump=argc>9?std::clamp(_wtoi(argv[9]),1,480):16;
    fs::path dst=argv[2];
    for(int i=0;i<frames;i++){
        if(i){sim.advance(jump);sim.observe();}
        fs::path file=dst;
        if(frames>1)file=dst.parent_path()/(dst.stem().wstring()+fmt(L"-%04d.bmp",i));
        check(!fs::exists(file),"Capture file already exists");
        render();saveFrame(file);
    }
}
void interactive(HWND win,HDC dcWindow){
    water::pool.init(project/L"build");
    in3D=true;water::pool.choose(0);
    ShowWindow(win,SW_SHOW);
    auto time=Clock::now();
    double budget=0.,budget3=0.;
    while(running){
        auto current=Clock::now();
        double elapsed=std::clamp(std::chrono::duration<double>(current-time).count(),0.,.08);
        time=current;
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(!running)break;
        RECT size{};GetClientRect(win,&size);
        if(!size.right||!size.bottom||IsIconic(win)){
            WaitMessage();time=Clock::now();continue;
        }
        layout(size.right,size.bottom);
        if(in3D){
            auto& tank=water::pool;
            if(!water::help3&&!tank.paused){
                budget3=std::min(22.,budget3+elapsed*water::playback[tank.rate]/water::stepTime);
                int steps=int(budget3);budget3-=steps;
                tank.advance(steps);
                if(water::demo&&tank.time()>1.24)tank.reset();
            }
            water::show();SwapBuffers(dcWindow);
            if(water::help3||tank.paused)MsgWaitForMultipleObjects(0,nullptr,FALSE,65,QS_ALLINPUT);
            else std::this_thread::sleep_until(time+std::chrono::microseconds(15200));
            continue;
        }
        if(!guide&&!cfg.paused){
            if(drag.action==TANK&&cfg.tool>=1&&cfg.tool<=3)adjust(mx,my);
            budget=std::min(32.,budget+elapsed*speeds[cfg.rate]/dt);
            int steps=int(budget);
            budget-=steps;
            if(steps>0){sim.advance(steps,false);refresh=true;}
        }
        if(refresh){
            bool record=sim.history.empty()||sim.seconds()-sim.history.back().t>=.045||cfg.paused;
            sim.observe(record);refresh=false;
        }
        render();SwapBuffers(dcWindow);
        if(guide||cfg.paused)MsgWaitForMultipleObjects(0,nullptr,FALSE,65,QS_ALLINPUT);
        else std::this_thread::sleep_until(time+std::chrono::microseconds(15200));
    }
}
int wmain(int argc,wchar_t** argv){
    bool batch=argc>1;
    try{
        SetProcessDPIAware();
        HINSTANCE instance=GetModuleHandleW(nullptr);
        WNDCLASSW cls{};
        cls.style=CS_OWNDC;
        cls.lpfnWndProc=water::messages; cls.hInstance=instance;
        cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
        cls.lpszClassName=L"FluidWindow";
        if (!RegisterClassW(&cls)) throw std::runtime_error("Failed to register window");
        RECT desktop{};
        SystemParametersInfoW(SPI_GETWORKAREA,0,&desktop,0);
        int w=batch?1600:std::min(2440,int((desktop.right-desktop.left)*.91));
        int h=batch?1000:std::min(int(w*.635),int((desktop.bottom-desktop.top)*.87));
        if(batch&&argc>7){w=std::clamp(_wtoi(argv[6]),1056,3840);h=std::clamp(_wtoi(argv[7]),670,2160);}
        DWORD style=batch?WS_POPUP:WS_OVERLAPPEDWINDOW;
        RECT r={0,0,w,h};
        AdjustWindowRect(&r,style,FALSE);
        HWND win=CreateWindowW(cls.lpszClassName,L"Fluid",style,
            (desktop.left+desktop.right-w)/2,(desktop.top+desktop.bottom-h)/2,
            r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
        if(!win) throw std::runtime_error("Cannot open the window");
        HDC dc=GetDC(win);
        PIXELFORMATDESCRIPTOR p{};
        p.nSize=sizeof(p);p.nVersion=1;p.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
        p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=32;p.cDepthBits=24;
        if(!SetPixelFormat(dc,ChoosePixelFormat(dc,&p),&p)) throw std::runtime_error("No OpenGL display found");
        HGLRC context=wglCreateContext(dc);
        if(!wglMakeCurrent(dc,context)) throw std::runtime_error("Cannot start OpenGL");
        wchar_t exe[32768]{};
        GetModuleFileNameW(nullptr,exe,32768);
        project=fs::path(exe).parent_path().parent_path();
        sim.init(fs::path(exe).parent_path());layout(w,h);
        if(batch)batchRun(argc,argv);
        else interactive(win,dc);
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);
        ReleaseDC(win,dc);DestroyWindow(win);
        return 0;
    } catch(const std::exception& error) {
        if(batch) std::cerr<<error.what()<<std::endl;
        else MessageBoxA(nullptr,error.what(),"Fluid",MB_ICONERROR|MB_OK);
        return 1;
    }
}
