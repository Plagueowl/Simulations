#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>

#undef near
#undef far
#include <chrono>
#include <thread>
#include <iostream>
#include "Draw.h"

extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement=1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
}

namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
bool running=true, fullscreen=false;
WINDOWPLACEMENT oldPosition{sizeof(WINDOWPLACEMENT)};

void toggleScreen(HWND win) {
    if (!fullscreen) {
        GetWindowPlacement(win,&oldPosition);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&monitor);
        RECT r=monitor.rcMonitor;
        SetWindowLongPtrW(win,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(win,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(win,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
        SetWindowPlacement(win,&oldPosition);
        SetWindowPos(win,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    }
    fullscreen=!fullscreen;
}

void saveFrame(const fs::path& output) {
    std::vector<unsigned char> buffer(windowW*windowH*4);
    glReadBuffer(GL_BACK);
    glReadPixels(0,0,windowW,windowH,0x80E1,GL_UNSIGNED_BYTE,buffer.data());
    if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL error while rendering");
    BITMAPFILEHEADER h{};BITMAPINFOHEADER info{};
    h.bfType=0x4D42;h.bfOffBits=sizeof(h)+sizeof(info);
    h.bfSize=DWORD(h.bfOffBits+buffer.size());
    info.biSize=sizeof(info);info.biWidth=windowW;info.biHeight=windowH;
    info.biPlanes=1;info.biBitCount=32;
    std::ofstream out(output,std::ios::binary);
    out.write(reinterpret_cast<char*>(&h),sizeof(h));
    out.write(reinterpret_cast<char*>(&info),sizeof(info));
    out.write(reinterpret_cast<char*>(buffer.data()),buffer.size());
    if(!out) throw std::runtime_error("Cannot save frame");
}
