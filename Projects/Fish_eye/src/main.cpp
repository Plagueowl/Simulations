#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include "eye.hpp"
#include "rtx.hpp"
#include <algorithm>
#include <chrono>
#include <memory>

constexpr int width=640, height=440;
constexpr wchar_t title[]=L"Fish Eye | Fishbowl Optics";
struct View { double offset, depth, yaw, pitch; bool flat; };
constexpr View presets[]={{0,0,0,.12,false},{.83,0,0,.12,false},{0,0,0,pi/2,true}};
View view=presets[0];
std::vector<std::uint32_t> pixels(width*height);
BITMAPINFO bitmap{};
double glassTir=0, waterTir=0, directAir=0;
double focus=defaultRetina, renderMs=0;
constexpr int previewSamples=5;
constexpr UINT_PTR refineTimer=1;
int renderedSamples=pupilSamples;
int eyeMode=0;
bool rawRetina=false, bowlDiagram=false;
std::unique_ptr<RtxRenderer> renderer;
std::vector<std::uint32_t> retinalPixels(width*height), invertedPixels(width*height);
std::vector<unsigned char> classes(width*height);
std::wstring gpuName;

Vec eye() { return {view.offset,view.depth,0}; }

void render(int samples=pupilSamples) {
    const auto started=std::chrono::steady_clock::now();
    renderer->render(view.offset,view.depth,view.yaw,view.pitch,view.flat,focus,samples,eyeMode,
                     pixels.data(),retinalPixels.data(),classes.data());
    renderedSamples=samples;
    std::reverse_copy(retinalPixels.begin(),retinalPixels.end(),invertedPixels.begin());
    const double total=static_cast<double>(std::count_if(classes.begin(),classes.end(),[](auto c){ return c!=4; }));
    glassTir=100.*std::count(classes.begin(),classes.end(),2)/total;
    waterTir=100.*std::count(classes.begin(),classes.end(),1)/total;
    directAir=100.*std::count(classes.begin(),classes.end(),3)/total;
    renderMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
}
bool save(const char* path,const std::vector<std::uint32_t>& frame) {
    BITMAPFILEHEADER header{};
    header.bfType=0x4d42;
    header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);
    header.bfSize=header.bfOffBits+width*height*4;
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<char*>(&header),sizeof(header));
    out.write(reinterpret_cast<char*>(&bitmap.bmiHeader),sizeof(bitmap.bmiHeader));
    out.write(reinterpret_cast<const char*>(frame.data()),width*height*4);
    return bool(out);
}

void line(HDC dc,int x1,int y1,int x2,int y2,COLORREF color,int w=1) {
    HPEN pen=CreatePen(PS_SOLID,w,color);
    HGDIOBJ old=SelectObject(dc,pen);
    MoveToEx(dc,x1,y1,nullptr);
    LineTo(dc,x2,y2);
    SelectObject(dc,old);
    DeleteObject(pen);
}
constexpr COLORREF colors[]={RGB(246,195,111),RGB(95,230,214),RGB(178,159,255)};
void label(HDC dc,int x,int y,const wchar_t* text,COLORREF color=RGB(213,225,230)) {
    SetTextColor(dc,color);
    TextOutW(dc,x,y,text,lstrlenW(text));
}
void diagram(HDC dc,int x,int y,int size) {
    const double scale=size*.32;
    auto sx=[&](double a){return x+size/2+int(a*scale);};
    auto sy=[&](double b){return y+int(size*.45-b*scale);};
    auto segment=[&](Vec a,Vec b,COLORREF c,int w=1) {
        line(dc,sx(a.x),sy(a.y),sx(b.x),sy(b.y),c,w);
    };
    const COLORREF wall=RGB(109,132,152);
    if (!view.flat) {
        for (double rad : {inner,outer}) {
            const double angle=std::asin(rim/rad);
            Vec previous{rad*std::cos(angle),rim,0};
            for (int i=1;i<=160;++i) {
                const double a=angle-(pi+2*angle)*i/160;
                const Vec p{rad*std::cos(a),rad*std::sin(a),0};
                segment(previous,p,wall);
                previous=p;
            }
        }
        const double g=std::sqrt(1-gravel*gravel);
        segment({-g,gravel,0},{g,gravel,0},wall);
    }
    const double edge=view.flat ? 1.48 : std::sqrt(1-fill*fill);
    segment({-edge,fill,0},{edge,fill,0},RGB(64,137,166),2);
    const int clip=SaveDC(dc);
    IntersectClipRect(dc,x,y,x+size,y+size);
    for (double angle : {-78.,12.,43.,76.,115.}) {
        const double a=angle*pi/180;
        for (const auto& s : guide({eye(),{std::cos(a),std::sin(a),0},Water},view.flat)) {
            const Vec normal=s.normal*.10;
            segment(s.end-normal,s.end+normal,RGB(131,146,150));
            segment(s.start,s.end,colors[s.medium],2);
            if (s.tir) {
                line(dc,sx(s.end.x)-3,sy(s.end.y)-3,sx(s.end.x)+4,sy(s.end.y)+4,RGB(255,116,116),2);
                line(dc,sx(s.end.x)-3,sy(s.end.y)+3,sx(s.end.x)+4,sy(s.end.y)-4,RGB(255,116,116),2);
            }
        }
    }
    RestoreDC(dc,clip);
    label(dc,sx(view.offset)-4,sy(view.depth)-8,L"+");
}
void eyeDiagram(HDC dc,int x,int y,int size) {
    const double scale=size*.13;
    auto sx=[&](double a){return x+size/2+int(a*scale);};
    auto sy=[&](double b){return y+int(size*.41-b*scale);};
    auto segment=[&](Vec a,Vec b,COLORREF c,int w=1) {
        line(dc,sx(a.x),sy(a.y),sx(b.x),sy(b.y),c,w);
    };
    for (double r : {.35,.67,1.}) {
        Vec last{r,0,0};
        for (int i=1;i<=72;++i) {
            const double a=2*pi*i/72;
            const Vec p{r*std::cos(a),r*std::sin(a),0};
            segment(last,p,RGB(97,87,136));
            last=p;
        }
    }
    Vec last{focus*std::cos(-.52),focus*std::sin(-.52),0};
    for (int i=1;i<=48;++i) {
        const double a=-.52+1.04*i/48;
        const Vec p{focus*std::cos(a),focus*std::sin(a),0};
        segment(last,p,colors[Air],2);
        last=p;
    }
    for (double h : {-.58,-.30,0.,.30,.58}) {
        const Vec entry{-std::sqrt(1-h*h),h,0};
        const EyePath path=throughLens(entry,{1,0,0});
        segment({-3.1,h,0},entry,colors[Water]);
        Vec p=entry;
        for (int i=1;i<=32;++i) {
            const Vec next=path.orbit.point(path.orbit.exitPhase*i/32);
            segment(p,next,colors[Glass],2);
            p=next;
        }
        const Vec spot=retinalHit(path,focus);
        segment(p,spot,colors[Water]);
        line(dc,sx(spot.x)-2,sy(spot.y),sx(spot.x)+3,sy(spot.y),colors[Air],2);
    }
    label(dc,x+5,y+int(size*.68),L"Parallel rays  >  GRIN lens  >  Retina");
}
void binocularDiagram(HDC dc,int x,int y) {
    constexpr int cx=93, cy=61, r=49;
    for (int side : {-1,1}) {
        const bool active=eyeMode==1 || eyeMode==(side<0 ? 2 : 3);
        const COLORREF color=active ? colors[side<0 ? Water : Glass] : RGB(71,77,87);
        const int lens=x+cx+side*12;
        const int center=x+cx;
        for (int i=0;i<64;++i) {
            const double a=side*eyeToe-eyeHalfField+i*2*eyeHalfField/64;
            const double b=a+2*eyeHalfField/64;
            line(dc,center+int(r*sin(a)),y+cy-int(r*cos(a)),
                    center+int(r*sin(b)),y+cy-int(r*cos(b)),color,2);
        }
        line(dc,lens,y+cy,lens+int(25*sin(side*eyeToe)),y+cy-int(25*cos(eyeToe)),color,2);
        label(dc,lens-3,y+cy,L"+",color);
    }
    label(dc,x+80,y,L"Front");
    label(dc,x+153,y+27,L"Left and right eye fields");
    label(dc,x+153,y+50,L"30 deg overlap in front");
    label(dc,x+153,y+73,L"40 deg blind sector behind");
}
std::wstring status;
LRESULT CALLBACK window(HWND hwnd,UINT msg,WPARAM key,LPARAM data) {
    if (msg==WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        RECT bounds; GetClientRect(hwnd,&bounds);
        HBRUSH bg=CreateSolidBrush(RGB(16,27,36));
        FillRect(dc,&bounds,bg);
        DeleteObject(bg);
        SetBkMode(dc,TRANSPARENT);
        HGDIOBJ font=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
        const int w=std::max(220,std::min<int>((bounds.right-54)/2,(bounds.bottom-255)*width/height));
        const int h=w*height/width, side=w+36;
        label(dc,16,14,L"FISH EYE  /  BOWL AND RETINA",colors[Water]);
        label(dc,side,14,gpuName.c_str(),colors[Water]);
        const wchar_t* views[]={L"Bowl POV  |  Centered point view",L"Bowl POV  |  Both eyes, 360 deg map",
                                 L"Bowl POV  |  Left eye only",L"Bowl POV  |  Right eye only"};
        label(dc,16,37,views[eyeMode]);
        label(dc,side,37,eyeMode ? L"Retinal panorama  |  Plum: outside visual field" :
              (rawRetina ? L"Retina  |  Anatomical orientation" : L"Retina  |  Oriented for comparison"));
        StretchDIBits(dc,16,58,w,h,0,0,width,height,pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
        const auto& image=rawRetina && !eyeMode ? invertedPixels : retinalPixels;
        StretchDIBits(dc,side,58,w,h,0,0,width,height,image.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
        wchar_t metrics[160];
        swprintf_s(metrics,L"Direct to room %.1f%%   |   First TIR: glass %.1f%%, water %.1f%%",
                   directAir,glassTir,waterTir);
        label(dc,16,68+h,metrics);
        swprintf_s(metrics,L"Retina %.3f lens radii   |   %d rays per pixel   |   %.0f ms",
                   focus,renderedSamples,renderMs);
        label(dc,side,68+h,metrics);
        label(dc,16,97+h,L"1 Center   2 Near wall   3 Flat surface");
        label(dc,16,119+h,L"Arrows Look   |   A / D Move   |   W / S Change height");
        label(dc,16,141+h,L"[ / ] Change focus   |   R Rotate retina   |   F Save both");
        label(dc,16,163+h,L"B Cycle eye views   |   G Ray diagram   |   0 Reset focus");
        if (!status.empty()) label(dc,16,186+h,status.c_str(),colors[Air]);
        if (bowlDiagram) {
            label(dc,side,95+h,L"BOWL CROSS-SECTION  |  x Total reflection");
            diagram(dc,side,109+h,141);
        } else if (eyeMode) {
            label(dc,side,95+h,L"HORIZONTAL EYE PLACEMENT");
            binocularDiagram(dc,side,117+h);
        } else {
            label(dc,side,95+h,L"RAYS FOCUSING ON THE RETINA");
            eyeDiagram(dc,side,109+h,143);
        }        SelectObject(dc,font);
        EndPaint(hwnd,&ps);
        return 0;
    }
    if (msg==WM_TIMER && key==refineTimer) {
        KillTimer(hwnd,refineTimer);
        try { render(); }
        catch (const std::exception& error) { MessageBoxA(hwnd,error.what(),"RTX render error",MB_OK|MB_ICONERROR); }
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    }
    if (msg==WM_KEYDOWN) {
        status.clear();
        switch (key) {
        case '1': case '2': case '3': view=presets[key-'1']; break;
        case VK_LEFT: view.yaw-=.13; break;
        case VK_RIGHT: view.yaw+=.13; break;
        case VK_UP: view.pitch=std::min(pi/2,view.pitch+.13); break;
        case VK_DOWN: view.pitch=std::max(-pi/2,view.pitch-.13); break;
        case 'A': view.offset=std::max(-.86,view.offset-.04); break;
        case 'D': view.offset=std::min(.86,view.offset+.04); break;
        case 'W': view.depth=std::min(.28,view.depth+.04); break;
        case 'S': view.depth=std::max(-.45,view.depth-.04); break;
        case VK_OEM_4: focus=std::max(1.60,focus-.025); break;
        case VK_OEM_6: focus=std::min(2.85,focus+.025); break;
        case '0': focus=defaultRetina; break;
        case 'B': eyeMode=(eyeMode+1)%4; break;
        case 'R':
            if (eyeMode) return 0;
            rawRetina=!rawRetina;
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case 'G':
            bowlDiagram=!bowlDiagram;
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case 'F':
            KillTimer(hwnd,refineTimer);
            try { if (renderedSamples!=pupilSamples) render(); }
            catch (const std::exception& error) {
                MessageBoxA(hwnd,error.what(),"RTX render error",MB_OK|MB_ICONERROR);
                return 0;
            }
            status=(save("FishEye-bowl.bmp",pixels) &&
                    save("FishEye-retina.bmp",rawRetina && !eyeMode ? invertedPixels : retinalPixels))
                ? L"Saved FishEye-bowl.bmp and FishEye-retina.bmp" : L"Could not save both captures";
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        default: return 0;
        }
        try {
            render(previewSamples);
            SetTimer(hwnd,refineTimer,140,nullptr);
        } catch (const std::exception& error) {
            MessageBoxA(hwnd,error.what(),"RTX render error",MB_OK|MB_ICONERROR);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    }
    if (msg==WM_GETMINMAXINFO) {
        auto* sizing=reinterpret_cast<MINMAXINFO*>(data);
        sizing->ptMinTrackSize={850,590};
        return 0;
    }
    if (msg==WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd,msg,key,data);
}
int check() {
    auto close=[](double a,double b){return std::abs(a-b)<1e-6;};
    auto d=[](double degrees){double a=degrees*pi/180; return Vec{std::sin(a),std::cos(a),0};};
    const Vec n{0,-1,0};
    const auto normal=dielectric(d(0),n,1.333,1.);
    const auto oblique=dielectric(d(30),n,1.333,1.);
    const auto back=dielectric(oblique.transmitted*(-1),n*(-1),1.,1.333);
    const auto shell=guide({{0,0,0},{1,0,0},Water},false);
    const auto edge=guide({{.85,0,0},{0,0,-1},Water},false);
    const auto top=guide({{0,0,0},{0,1,0},Water},false);
    const auto gap=guide({{0,0,0},unit({1,1,0}),Water},false);
    if (!close(normal.reflectance,std::pow(.333/2.333,2)) ||
        !close(oblique.transmitted.x,.6665) || !close(back.transmitted.x,-.5) ||
        dielectric(d(48),n,1.333,1.).tir || !dielectric(d(49),n,1.333,1.).tir ||
        dielectric(d(41),n,1.52,1.).tir || !dielectric(d(42),n,1.52,1.).tir ||
        shell.size()!=3 || shell[0].medium!=Water || shell[1].medium!=Glass ||
        shell[2].medium!=Air || !close(shell[0].end.x,inner) || !close(shell[1].end.x,outer) ||
        edge.size()<2 || !edge[1].tir || top.size()!=2 || top.back().medium!=Air ||
        gap.size()<3 || gap[1].medium!=Air || gap[2].medium!=Glass) return 1;
    double sumFocused=0, sumDefocused=0;
    for (int i=0;i<1000;++i) {
        const double h=pupilRadius*std::sqrt((i+.5)/1000);
        const Vec entry{-std::sqrt(1-h*h),h,0};
        const EyePath path=throughLens(entry,{1,0,0});
        const Vec exit=path.orbit.point(path.orbit.exitPhase);
        const EyePath reverse=throughLens(unit(exit),path.outside*(-1));
        const Vec returnPoint=reverse.orbit.point(reverse.orbit.exitPhase);
        if (!close(dot(exit,exit),1) || dot(returnPoint-entry,returnPoint-entry)>1e-12 ||
            !close(reverse.outside.x,-1) || path.transmission<=0) return 1;
        const double sharp=retinalHit(path,defaultRetina).y;
        const double blur=retinalHit(path,2.55).y;
        sumFocused+=sharp*sharp;
        sumDefocused+=blur*blur;
    }
    const double rms=std::sqrt(sumFocused/1000), blurred=std::sqrt(sumDefocused/1000);
    if (rms>.006 || blurred<.10) return 1;
    int unionCount=0, overlap=0;
    for (int i=0;i<720;++i) {
        const double a=(i+.5)*pi/360-pi;
        const BinocularRay left=binocularRay({},a,0,0,0,2);
        const BinocularRay right=binocularRay({},a,0,0,0,3);
        const BinocularRay both=binocularRay({},a,0,0,0,1);
        unionCount+=left.visible || right.visible;
        overlap+=left.visible && right.visible;
        if (both.visible!=(left.visible || right.visible)) return 1;
    }
    if (unionCount!=640 || overlap!=60) return 1;
    const auto edgeEye=binocularRay({.86,-.45,0},.5,0,0,0,1);
    if (sqrt(dot(edgeEye.origin,edgeEye.origin))+lensToBowl>=inner) return 1;
    std::puts("PASS: binocular horizontal coverage 320 deg, overlap 30 deg, safe eye placement.");
    std::puts("PASS: Snell, reversibility, Fresnel, critical angles, shell, rim and air gap.");
    std::printf("PASS: GRIN exit and reversibility; focal spots %.5f R (default), %.5f R (2.55 R).\n",
                rms,blurred);
    return 0;
}
int run(int argc,char** argv) {
    bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=width;
    bitmap.bmiHeader.biHeight=-height;
    bitmap.bmiHeader.biPlanes=1;
    bitmap.bmiHeader.biBitCount=32;
    if (argc==2 && std::strcmp(argv[1],"--check")==0) return check();
    wchar_t executable[32768]{};
    if (!GetModuleFileNameW(nullptr,executable,32768)) throw std::runtime_error("Cannot locate executable.");
    const auto build = std::filesystem::path(executable).parent_path();
    std::filesystem::current_path(build.parent_path());
    renderer=std::make_unique<RtxRenderer>(width,height,build/"rtx_kernel.ptx");
    gpuName.assign(renderer->name().begin(),renderer->name().end());
    std::printf("CUDA renderer: %s\n",renderer->name().c_str());
    if (argc==2 && std::strcmp(argv[1],"--benchmark")==0) {
        for (int i=0;i<3;++i) {
            view=presets[i];
            render();
            for (int samples : {previewSamples,pupilSamples}) {
                double total=0;
                for (int j=0;j<5;++j) { render(samples); total+=renderMs; }
                std::printf("Preset %d, %2d samples: %.1f ms\n",i+1,samples,total/5);
            }
        }
        return 0;
    }
    if (argc==2 && std::strcmp(argv[1],"--check-gpu")==0) {
        render();
        if (directAir<76 || directAir>77 || pixels==retinalPixels) return 1;
        for (int y : {35,109,180,238,320,400}) for (int x : {32,158,290,354,480,603}) {
            const int i=y*width+x;
            const Vec d=lookDirection((x+.5-width/2.)*2.65/width,
                                      (height/2.-y-.5)*2.65/width,view.yaw,view.pitch);
            if (classes[i]!=classify({eye(),d,Water},false)) return 1;
            const Vec expected[]={radiance({eye(),d,Water},false),
                retinalRadiance(eye(),d,{1,0,0},false,focus)};
            const std::uint32_t actual[]={pixels[i],retinalPixels[i]};
            for (int j=0;j<2;++j) {
                const double values[]={expected[j].z,expected[j].y,expected[j].x};
                for (int c=0;c<3;++c) {
                    const int host=int(std::lround(255*std::pow(std::clamp(values[c],0.,1.),1/2.2)));
                    const int gpu=int((actual[j]>>(8*c))&255);
                    if (std::abs(gpu-host)>2) return 1;
                }
            }
        }
        const auto sharp=retinalPixels;
        const auto bowl=pixels;
        focus=2.55;
        render();
        if (retinalPixels==sharp || pixels!=bowl) return 1;
        eyeMode=1;
        view=presets[0];
        render();
        const int middle=(height/2)*width;
        if (classes[middle]!=4 || classes[middle+width/2]==4 ||
            retinalPixels[middle]!=0x221a30 || retinalPixels[middle+width/2]==0x221a30) return 1;
        std::puts("PASS: RTX binocular panorama shows the front and masks the rear blind zone.");
        std::puts("PASS: RTX bowl and retinal pixels match host optics; focus changes only the retina.");
        return 0;
    }
    if (argc==2 && std::strcmp(argv[1],"--export")==0) {
        std::filesystem::create_directories("renders");
        const char* names[]={"renders/01-center.bmp","renders/02-near-wall.bmp","renders/03-flat-surface.bmp"};
        const char* eyes[]={"renders/01-center-retina.bmp","renders/02-near-wall-retina.bmp",
                            "renders/03-flat-surface-retina.bmp"};
        for (int i=0;i<3;++i) {
            view=presets[i];
            render();
            if (!save(names[i],pixels) || !save(eyes[i],retinalPixels)) return 1;
            std::printf("%s: direct %.2f%%, first TIR glass %.2f%%, water %.2f%%\n",names[i],directAir,glassTir,waterTir);
        }
        view=presets[0];
        focus=2.55;
        render();
        if (!save("renders/04-center-defocused-retina.bmp",retinalPixels)) return 1;
        focus=defaultRetina;
        eyeMode=1;
        render();
        return save("renders/05-binocular-bowl.bmp",pixels) &&
               save("renders/05-binocular-retina.bmp",retinalPixels) ? 0 : 1;
    }
    const bool checkUi=argc==2 && std::strcmp(argv[1],"--check-ui")==0;
    if (argc!=1 && !checkUi) return 2;
    render();
    const HINSTANCE instance=GetModuleHandleW(nullptr);
    WNDCLASSW cls{};
    cls.hInstance=instance;
    cls.lpfnWndProc=window;
    cls.lpszClassName=L"FishEyeOpticsWindow";
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if (!RegisterClassW(&cls)) return 1;
    HWND hwnd=CreateWindowW(cls.lpszClassName,title,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
                            1280,740,nullptr,nullptr,instance,nullptr);
    if (!hwnd) {
        std::fprintf(stderr,"CreateWindowW failed: %lu\n",GetLastError());
        return 1;
    }
    if (checkUi) {
        SendMessageW(hwnd,WM_KEYDOWN,'2',0);
        const bool nearWall=view.offset>.8 && glassTir>20;
        SendMessageW(hwnd,WM_KEYDOWN,'3',0);
        const bool flatSurface=view.flat && waterTir>50;
        SendMessageW(hwnd,WM_KEYDOWN,VK_OEM_6,0);
        const bool adjusted=focus>defaultRetina && renderedSamples==previewSamples;
        SendMessageW(hwnd,WM_TIMER,refineTimer,0);
        const bool refined=renderedSamples==pupilSamples;
        SendMessageW(hwnd,WM_KEYDOWN,'R',0);
        SendMessageW(hwnd,WM_KEYDOWN,'B',0);
        const bool switched=eyeMode==1 && renderedSamples==previewSamples;
        DestroyWindow(hwnd);
        if (!switched || !nearWall || !flatSurface || !adjusted || !refined || !rawRetina) return 1;
        std::puts("PASS: native window creation and preset keyboard handling.");
        return 0;
    }
    ShowWindow(hwnd,SW_SHOW);
    MSG msg;
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}





int main(int argc,char** argv) {
    try { return run(argc,argv); }
    catch (const std::exception& error) {
        std::fprintf(stderr,"%s\n",error.what());
        if (argc==1) MessageBoxA(nullptr,error.what(),"Fish Eye",MB_OK|MB_ICONERROR);
        return 1;
    }
}
