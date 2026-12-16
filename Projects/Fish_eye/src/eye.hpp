#pragma once
#include "optics.hpp"

constexpr double lensCore=1.560, lensSurface=1.365, ocular=1.336;
constexpr double lensGradient=lensCore*lensCore-lensSurface*lensSurface;
constexpr double lensToBowl=.0125; // 1.5 mm lens radius in a 120 mm bowl
constexpr double defaultRetina=2.057, pupilRadius=.62;
constexpr int pupilSamples=49;

OPTICS Vec cross(Vec a,Vec b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
struct Orbit {
    Vec entry, velocity;
    double exitPhase;
    OPTICS Vec point(double phase) const { return entry*cos(phase)+velocity*sin(phase); }
    OPTICS Vec tangent(double phase) const { return velocity*cos(phase)-entry*sin(phase); }
};
OPTICS Orbit lensOrbit(Vec entry,Vec inside) {
    // n² = n_core² - b |r|². In dτ = ds/n, position obeys r'' = -b r.
    const Vec v=inside*(lensSurface/sqrt(lensGradient));
    return {entry,v,atan2(-2*dot(entry,v),dot(v,v)-1)};
}

struct EyePath {
    Orbit orbit;
    Vec outside;
    double transmission;
};
OPTICS EyePath throughLens(Vec entry,Vec direction) {
    const Split enter=dielectric(direction,entry,ocular,lensSurface);
    const Orbit orbit=lensOrbit(entry,enter.transmitted);
    const Vec exit=unit(orbit.point(orbit.exitPhase));
    const Split leave=dielectric(unit(orbit.tangent(orbit.exitPhase)),exit*(-1),lensSurface,ocular);
    return {orbit,leave.transmitted,(1-enter.reflectance)*(1-leave.reflectance)};
}

OPTICS Vec retinalHit(EyePath path,double radius) {
    const Vec surface=unit(path.orbit.point(path.orbit.exitPhase));
    const double b=dot(surface,path.outside);
    return surface+path.outside*(-b+sqrt(b*b+radius*radius-1));
}

OPTICS Vec lookDirection(double x,double y,double yaw,double pitch) {
    const Vec forward{sin(yaw)*cos(pitch),sin(pitch),-cos(yaw)*cos(pitch)};
    const Vec right{cos(yaw),0,sin(yaw)};
    const Vec up=cross(right,forward);
    const double a=sqrt(x*x+y*y);
    return a<eps ? forward : unit(forward*cos(a)+(right*x+up*y)*(sin(a)/a));
}

OPTICS Vec retinalRadiance(Vec eye,Vec axis,Vec cameraRight,bool flat,double retinaRadius,
                          int samples=pupilSamples,Vec opticalAxis={},double transverse=1.) {
    // Intersect the reverse chief direction with the retina behind the lens.
    const Vec axial=opticalAxis*dot(axis,opticalAxis);
    const double inverseSquared=1/(transverse*transverse);
    const Vec gradient=axial+(axis-axial)*inverseSquared;
    const Vec retina=axis*(-retinaRadius/sqrt(dot(axis,gradient)));
    const Vec retinalNormal=unit(gradient);
    const Vec u=unit(cameraRight-axis*dot(cameraRight,axis));
    const Vec v=cross(axis,u);
    Vec sum{};
    double geometricWeight=0;
    for (int k=0;k<samples;++k) {
        const double rho=pupilRadius*sqrt((k+.5)/samples);
        const double phi=k*2.399963229728653;
        const double cap=sqrt(1-rho*rho);
        const Vec rear=axis*(-cap)+(u*cos(phi)+v*sin(phi))*rho;
        const Vec link=rear-retina;
        const double distance2=dot(link,link);
        const Vec toLens=link*(1/sqrt(distance2));
        const double weight=fmax(0.,dot(retinalNormal,toLens))*(-dot(rear,toLens))/(cap*distance2);
        const EyePath path=throughLens(rear,toLens);
        geometricWeight+=weight;
        if (path.transmission==0) continue;
        const Vec front=unit(path.orbit.point(path.orbit.exitPhase));
        // Treat the nearly index-matched cornea as transparent at this scale.
        const Ray ray{eye+front*lensToBowl,path.outside,Water};
        sum=sum+radiance(ray,flat)*(weight*path.transmission);
    }
    return sum*(1/geometricWeight);
}

// Horizontal field fit: 175 degrees effective per eye, 30 overlap, 320 union.
constexpr double eyeToe=72.5*pi/180, eyeHalfField=87.5*pi/180, eyeOffset=.030;
constexpr double retinaTransverse=.96;
struct BinocularRay { Vec direction, origin, opticalAxis, tangent; bool visible; };

OPTICS BinocularRay binocularRay(Vec head,double azimuth,double elevation,double yaw,double pitch,int mode) {
    const Vec forward=lookDirection(0,0,yaw,pitch);
    const Vec right{cos(yaw),0,sin(yaw)};
    const Vec up=cross(right,forward);
    const Vec horizontal=forward*cos(azimuth)+right*sin(azimuth);
    const Vec direction=horizontal*cos(elevation)+up*sin(elevation);
    const double side=mode==2 ? -1. : (mode==3 || azimuth>=0 ? 1. : -1.);
    const Vec opticalAxis=forward*cos(eyeToe)+right*(side*sin(eyeToe));
    // Keep both lenses submerged and clear of the wall at maximum navigation offsets.
    const double radius=sqrt(dot(head,head));
    if (radius>.94) head=head*(.94/radius);
    const Vec lens=head+right*(side*eyeOffset);
    const Vec tangent=right*cos(azimuth)-forward*sin(azimuth);
    return {direction,lens,opticalAxis,tangent,dot(direction,opticalAxis)>=cos(eyeHalfField)};
}
