#pragma once
#ifdef __CUDACC_RTC__
#define OPTICS __device__ __forceinline__
#else
#include <cmath>
#include <vector>
#define OPTICS inline
#endif

constexpr double pi = 3.141592653589793;
constexpr double eps = 1e-6, inner = 1, outer = 1.035, fill = .36, rim = .67, gravel = -.87;
struct Vec {
    double x=0, y=0, z=0;
    OPTICS Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    OPTICS Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    OPTICS Vec operator*(double s) const { return {x*s,y*s,z*s}; }
};
OPTICS double dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
OPTICS Vec unit(Vec v) { return v*(1/sqrt(dot(v,v))); }
enum Medium { Air, Water, Glass };
OPTICS double indexOf(Medium m) { return m==Air ? 1.000 : (m==Water ? 1.333 : 1.520); }
struct Ray { Vec p, d; Medium medium; };
struct Hit { double t=1e9; Vec normal; Medium next=Air; bool bed=false; };

OPTICS Hit boundary(Ray ray, bool flat) {
    Hit best;
    auto take = [&](double t, Vec n, Medium a, Medium b, bool bed=false) {
        if (t <= eps || t >= best.t) return;
        const bool outward = dot(n,ray.d)>0;
        if (ray.medium != (outward ? a : b)) return;
        best = {t, outward ? n*(-1) : n, outward ? b : a, bed};
    };
    auto plane = [&](double y) { return abs(ray.d.y)>eps ? (y-ray.p.y)/ray.d.y : -1.; };
    const double surface = plane(fill);
    Vec p = ray.p + ray.d*surface;
    if (flat || dot(p,p)<inner*inner)
        take(surface,{0,1,0},Water,Air);
    if (flat) return best;
    const double lip = plane(rim);
    p = ray.p + ray.d*lip;
    if (dot(p,p)>=inner*inner && dot(p,p)<=outer*outer)
        take(lip,{0,1,0},Glass,Air);
    const double floor = plane(gravel);
    p = ray.p + ray.d*floor;
    if (dot(p,p)<inner*inner && ray.medium==Water)
        take(floor,{0,1,0},Water,Water,true);
    const double radii[]={inner,outer};
    for (double radius : radii) {
        const double b = dot(ray.p,ray.d);
        const double disc = b*b-dot(ray.p,ray.p)+radius*radius;
        if (disc<=0) continue;
        const double root = sqrt(disc);
        const double roots[]={-b-root,-b+root};
        for (double t : roots) {
            p = ray.p+ray.d*t;
            if (p.y>=rim) continue;
            if (radius==outer) take(t,p*(1/radius),Glass,Air);
            else take(t,p*(1/radius),p.y<fill ? Water : Air,Glass);
        }
    }
    return best;
}

struct Split { Vec reflected, transmitted; double reflectance; bool tir; };
// Dielectric branch adapted from OptixPathTracer/src/device.cu.
// Evaluate both branches deterministically and allow different indices on either side.
OPTICS Split dielectric(Vec d, Vec n, double from, double to) {
    const double ci = fmin(1.,fmax(0.,-dot(d,n)));
    const double eta = from/to;
    const double sin2 = eta*eta*(1-ci*ci);
    Vec r = d+n*(2*ci);
    if (from==to) return {r,d,0,false};
    if (sin2>=1) return {r,{},1,true};
    const double ct = sqrt(1-sin2);
    const double s = (eta*ci-ct)/(eta*ci+ct);
    const double p = (ci-eta*ct)/(ci+eta*ct);
    return {r,unit(d*eta+n*(eta*ci-ct)),.5*(s*s+p*p),false};
}

#include "room.hpp"

OPTICS Vec scene(Ray ray, bool flat) {
    if (ray.medium==Water && flat) {
        const double wave = .5+.5*sin(33*ray.d.x)*sin(27*ray.d.z);
        return Vec{.027,.17,.21}*(.5+wave*.5);
    }
    if (ray.medium!=Air) return {};
    // A room surrounds the entire bowl. The nearest of six planes supplies radiance.
    double t=1e9;
    int face=0;
    const double origin[]={ray.p.x,ray.p.y,ray.p.z}, direction[]={ray.d.x,ray.d.y,ray.d.z};
    const double lower[]={-3,-1.08,-3.7}, upper[]={3,2.7,3.7};
    for (int axis=0;axis<3;++axis) {
        if (abs(direction[axis])<eps) continue;
        const bool positive=direction[axis]>0;
        const double distance=((positive ? upper[axis] : lower[axis])-origin[axis])/direction[axis];
        if (distance>eps && distance<t) { t=distance; face=2*axis+positive; }
    }
    bool furnished=false;
    const Vec furniture=decor(ray,t,furnished);
    if (furnished) return furniture;
    const Vec p=ray.p+ray.d*t;
    const double u=face<2 ? p.z : p.x, v=(face==2 || face==3) ? p.z : p.y;
    const int checker=(int(floor(u*2.5))+int(floor(v*2.5)))&1;
    const bool grid=abs(remainder(u,.4))<.014 || abs(remainder(v,.4))<.014;
    if (face==2) {
        const double rug=sqrt((p.x/1.95)*(p.x/1.95)+((p.z+2.03)/1.12)*((p.z+2.03)/1.12));
        if (rug<1) {
            const double shadow=1-.32*exp(-2.3*((p.x+.64)*(p.x+.64)+(p.z+2.75)*(p.z+2.75)));
            if (rug>.94 || (rug>.85 && rug<.881)) return Vec{.93,.55,.20}*shadow;
            const double grain=.95+.05*sin(145*p.x)*cos(137*p.z);
            return Vec{.58,.23,.38}*(grain*shadow);
        }
        const double seam=fabs(remainder(p.x,.31));
        if (seam<.009) return {.23,.115,.063};
        const double grain=.92+.08*sin(45*p.x+2*sin(p.z*4));
        return (checker ? Vec{.65,.39,.21} : Vec{.54,.30,.15})*grain;
    }
    if (face==3) {
        if (abs(p.x)<1.5 && abs(p.z)<.65)
            return abs(p.x)<.035 ? Vec{.24,.25,.24} : Vec{1,.94,.76};
        return grid ? Vec{.45,.47,.49} : Vec{.76,.77,.74};
    }
    if (face==4 && abs(u)<2.05 && v>.02 && v<2.03) {
        if (abs(remainder(u,1.03))<.035 || abs(v-1)<.04)
            return {.12,.19,.22};
        if (hypot(u-.78,v-1.45)<.25) return {1,.81,.39};
        return Vec{.26,.67,.88}*(.72+.28*v/2);
    }
    if (grid && v<.17) return {.27,.39,.35};
    if (v>.17 && v<.23) return {.92,.62,.27};
    if (face==4 && u>2.23 && u<2.83 && v>.56 && v<1.57) {
        if (u<2.27 || u>2.79 || v<.60 || v>1.53) return {.48,.22,.10};
        return fabs(u-2.53)<.15 && fabs(v-1.0)<.29 ? Vec{.64,.25,.36} : Vec{.82,.70,.44};
    }
    if (face<2 && abs(u)<1.5 && v<.15 && v>-.72)
        return checker ? Vec{.72,.52,.22} : Vec{.18,.28,.33};
    if (v<.17) return checker ? Vec{.47,.64,.55} : Vec{.42,.58,.49};
    return (face==4 ? Vec{.69,.79,.59} : Vec{.78,.64,.44})*(.83+.15*fmin(1.,v/2));
}

OPTICS Vec bedColor(Vec p) {
    const double ripple=.5+.5*sin(64*p.x+sin(39*p.z))*cos(77*p.z);
    return Vec{.46,.35,.22}*(.3+.7*ripple);
}

OPTICS Vec radiance(Ray ray, bool flat) {
    struct Branch { Ray ray; int depth; double weight; };
    Branch deferred[14];
    int waiting=0, depth=0;
    double weight=1;
    Vec sum{};
    for (;;) {
        if (depth<14 && weight>=.001) {
            const Hit h=boundary(ray,flat);
            if (h.t==1e9) {
                sum=sum+scene(ray,flat)*weight;
            } else {
                const Vec p=ray.p+ray.d*h.t;
                if (h.bed) {
                    sum=sum+bedColor(p)*weight;
                } else {
                    const Split s=dielectric(ray.d,h.normal,indexOf(ray.medium),indexOf(h.next));
                    const Ray reflected{p+s.reflected*eps,s.reflected,ray.medium};
                    ++depth;
                    if (s.tir) {
                        ray=reflected;
                    } else {
                        if (weight*s.reflectance>=.001 && depth<14)
                            deferred[waiting++]={reflected,depth,weight*s.reflectance};
                        ray={p+s.transmitted*eps,s.transmitted,h.next};
                        weight*=1-s.reflectance;
                    }
                    continue;
                }
            }
        }
        if (!waiting) return sum;
        const Branch next=deferred[--waiting];
        ray=next.ray;
        depth=next.depth;
        weight=next.weight;
    }
}

// 1 and 2 mark first total reflection in water and glass. 3 marks direct escape.
OPTICS int classify(Ray ray, bool flat) {
    for (int i=0;i<7;++i) {
        const Hit h=boundary(ray,flat);
        if (h.t==1e9 || h.bed) return !h.bed && ray.medium==Air ? 3 : 0;
        const Split s=dielectric(ray.d,h.normal,indexOf(ray.medium),indexOf(h.next));
        if (s.tir) return ray.medium==Water ? 1 : 2;
        ray={ray.p+ray.d*h.t+s.transmitted*eps,s.transmitted,h.next};
    }
    return 0;
}

#ifndef __CUDACC_RTC__
struct Segment { Vec start, end, normal; Medium medium; bool tir; };
std::vector<Segment> guide(Ray ray, bool flat) {
    std::vector<Segment> path;
    for (int i=0;i<9;++i) {
        const Hit h=boundary(ray,flat);
        if (h.t==1e9) {
            path.push_back({ray.p,ray.p+ray.d*2,{},ray.medium,false});
            break;
        }
        const Vec p=ray.p+ray.d*h.t;
        if (h.bed) {
            path.push_back({ray.p,p,{},ray.medium,false});
            break;
        }
        const Split s=dielectric(ray.d,h.normal,indexOf(ray.medium),indexOf(h.next));
        path.push_back({ray.p,p,h.normal,ray.medium,s.tir});
        const Vec d=s.tir ? s.reflected : s.transmitted;
        ray={p+d*eps,d,s.tir ? ray.medium : h.next};
    }
    return path;
}


#endif
