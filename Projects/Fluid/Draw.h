#pragma once
#include <GL/gl.h>
#include <array>
#include <cstdint>
#include <vector>
#include <string>
#include <stdexcept>
#include <fstream>
#include <filesystem>
#include <random>
#include <map>
#include <cstdarg>
#include <algorithm>
#include <cmath>
constexpr double pi=3.14159265358979323846,tau=pi*2;
template<class F> F glProc(const char *s) {
    auto p = wglGetProcAddress(s);
    if (reinterpret_cast<uintptr_t>(p)<4 || reinterpret_cast<intptr_t>(p)==-1)
        throw std::runtime_error(std::string("This app needs OpenGL 4.3. Missing ")+s);
    return reinterpret_cast<F>(p);
}
#define LOAD_GL(R,F,...) auto F=glProc<R (APIENTRY *)(__VA_ARGS__)>(#F)
using Text=std::wstring;
Text fmt(const wchar_t* pattern,...) {
    wchar_t b[256]{};
    va_list args;
    va_start(args,pattern);
    vswprintf_s(b,pattern,args);
    va_end(args);
    return b;
}
Text power(int e) {
    Text s=std::to_wstring(abs(e)),out=e<0 ? L"⁻" : L"";
    for (auto x:s) out+=L"⁰¹²³⁴⁵⁶⁷⁸⁹"[x-L'0'];
    return out;
}
Text sci(double v, int digits=2) {
    if(v==0) return L"0";
    int e=int(floor(log10(std::abs(v))));
    double a=v/pow(10.,e);
    if (round(abs(a)*pow(10.,digits))>=10.*pow(10.,digits)) {a/=10; e++;}
    return fmt(L"%.*f × 10",digits,a)+power(e);
}

using Color=unsigned int;
constexpr Color paper=0xEDF5FF, muted=0x98AEC7, dim=0x718AA7, border=0x213249;
constexpr Color cyan=0x58ECD0, blue=0x60AAFF, amber=0xFFBD64, ink=0x090F19;
int windowW=0,windowH=0;
double pixel=1,W=0,H=0;
void color(Color c0,double opacity=1) {
    glColor4ub((c0>>16)&255,(c0>>8)&255,c0&255,GLubyte(std::clamp(opacity,0.,1.)*255));
}
void flatView() {
    glViewport(0,0,windowW,windowH);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrtho(0,W,H,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
}
void width(double w) {glLineWidth(float(std::max(1.,w*pixel)));}
void rect(double x,double y,double w,double h,Color col,double opacity=1) {
    color(col,opacity);
    glRectd(x,y,x+w,y+h);
}
void line(double x,double y,double x2,double y2,Color col,double thickness=1,double opacity=1) {
    color(col,opacity);
    width(thickness);
    glBegin(GL_LINES);glVertex2d(x,y);glVertex2d(x2,y2);glEnd();
}
void disk(double x,double y,double r,Color col,double opacity=1,bool hollow=false,double thickness=1) {
    color(col,opacity); width(thickness);
    int n=std::max(24,int(r*1.4));
    glBegin(hollow ? GL_LINE_LOOP : GL_TRIANGLE_FAN);
    if (!hollow) glVertex2d(x,y);
    for(int i=0;i<=n;i++) glVertex2d(x+r*cos(tau*i/n),y+r*sin(tau*i/n));
    glEnd();
}
void box(double x,double y,double w,double h,double r,Color col,double opacity=1,bool outline=false) {
    color(col,opacity); width(1);
    glBegin(outline ? GL_LINE_LOOP : GL_TRIANGLE_FAN);
    if(!outline) glVertex2d(x+w/2,y+h/2);
    for(int i=0;i<=4;i++) {
        int k=i%4;
        for(int j=0;j<=(i==4?0:6);j++) {
            double a=pi*.5*(k+j/6.);
            glVertex2d(x+(k==0||k==3?w-r:r)+r*cos(a),y+(k<2?h-r:r)+r*sin(a));
        }
    }
    glEnd();
}

enum Font { SMALL, NORMAL, BOLD, VALUE, TITLE, BRAND, COUNT };
struct Glyph { int x,y,w,h,advance; };
struct Type {
    GLuint texture=0;
    double scale=0;
    int size=0, heights[COUNT]{};
    std::array<std::map<wchar_t,Glyph>,COUNT> chars;
    void generate() {
        double desired=std::clamp(round(pixel*16.)/16.,.6875,3.);
        if (scale==desired) return;
        scale=desired;
        size=scale<=1.35?1024:2048;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=size;
        bi.bmiHeader.biHeight=-size;
        bi.bmiHeader.biPlanes=1;
        bi.bmiHeader.biBitCount=32;
        HDC dc=CreateCompatibleDC(nullptr);
        void* bits=nullptr;
        auto dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if (!dib) throw std::runtime_error("Could not build the font atlas");
        auto old=SelectObject(dc,dib);
        memset(bits,0,size*size*4);
        SetTextColor(dc,RGB(255,255,255));
        SetBkMode(dc,TRANSPARENT);
        int sizes[]={13,16,16,18,32,23};
        int weights[]={600,400,600,600,600,600};
        Text glyphs=L"μνρφαβωλΔγ∂∇ητ℃→↑↓≈·°³²⁰¹⁴⁵⁶⁷⁸⁹⁻×·−–";
        for(wchar_t wc=32;wc<=126;wc++) glyphs+=wc;
        int x=2,y=2,row=0;
        for(int f=0;f<COUNT;f++) {
            auto font=CreateFontW(-int(round(sizes[f]*scale)),0,0,0,weights[f],0,0,0,
                DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                DEFAULT_PITCH,L"Segoe UI");
            auto before=SelectObject(dc,font);
            TEXTMETRICW metrics{};
            GetTextMetricsW(dc,&metrics);
            heights[f]=metrics.tmHeight;
            for(auto wc:glyphs) {
                SIZE m{};
                GetTextExtentPoint32W(dc,&wc,1,&m);
                if(x+m.cx+8>=size) {x=2;y+=row+6;row=0;}
                if (y+m.cy+4>=size) throw std::runtime_error("Font atlas is full");
                TextOutW(dc,x,y,&wc,1);
                chars[f][wc]={x-1,y-1,m.cx+3,m.cy+2,m.cx};
                x+=m.cx+7;
                row=std::max(row,(int)m.cy);
            }
            SelectObject(dc,before);
            DeleteObject(font);
        }
        GdiFlush();
        std::vector<unsigned char> alpha(size*size);
        for(int i=0;i<size*size;i++) alpha[i]=static_cast<unsigned char*>(bits)[4*i];
        SelectObject(dc,old);
        DeleteObject(dib); DeleteDC(dc);
        if(!texture) glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA,size,size,0,GL_ALPHA,GL_UNSIGNED_BYTE,alpha.data());
    }
    double measure(Font f,const Text& s) {
        int n=0; for(auto wc:s) n+=chars[f][wc].advance;
        return n/scale;
    }
    void draw(double x,double y,const Text& s,Font f,Color col,double align=0,double spacing=0) {
        if (s.empty()) return;
        x-=align*(measure(f,s)+spacing*(s.size()-1));
        y-=(heights[f]/2.+1)/scale;
        y=round(y*pixel)/pixel;
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,texture);
        color(col);
        glBegin(GL_QUADS);
        for(auto wc:s) {
            auto a=chars[f][wc];
            double u0=a.x/double(size),v0=a.y/double(size),du=a.w/double(size),dv=a.h/double(size);
            double l=round((x-1/scale)*pixel)/pixel,r=l+a.w/scale,b=y+a.h/scale;
            glTexCoord2d(u0,v0);glVertex2d(l,y);
            glTexCoord2d(u0+du,v0);glVertex2d(r,y);
            glTexCoord2d(u0+du,v0+dv);glVertex2d(r,b);
            glTexCoord2d(u0,v0+dv);glVertex2d(l,b);
            x+=a.advance/scale+spacing;
        }
        glEnd(); glDisable(GL_TEXTURE_2D);
    }
} typeface;
void label(double x,double y,const Text& s,Font f=NORMAL,Color col=paper,double align=0,double spacing=0) {
    typeface.draw(x,y,s,f,col,align,spacing);
}
