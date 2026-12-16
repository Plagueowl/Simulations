#pragma once

struct DecorHit {
    double t;
    Vec normal, color;
};

OPTICS void ellipsoid(DecorHit& hit,Ray ray,Vec center,Vec radius,Vec color) {
    const Vec delta=ray.p-center;
    const Vec p{delta.x/radius.x,delta.y/radius.y,delta.z/radius.z};
    const Vec d{ray.d.x/radius.x,ray.d.y/radius.y,ray.d.z/radius.z};
    const double a=dot(d,d), b=dot(p,d), disc=b*b-a*(dot(p,p)-1);
    if (disc<=0) return;
    const double t=(-b-sqrt(disc))/a;
    if (t<=eps || t>=hit.t) return;
    const Vec n=p+d*t;
    hit={t,unit({n.x/radius.x,n.y/radius.y,n.z/radius.z}),color};
}

OPTICS double boxDistance(Ray ray,Vec center,Vec half,Vec& normal) {
    const Vec p=ray.p-center;
    const double o[]={p.x,p.y,p.z}, d[]={ray.d.x,ray.d.y,ray.d.z}, e[]={half.x,half.y,half.z};
    double lo=0,hi=1e9;
    for (int axis=0;axis<3;++axis) {
        if (fabs(d[axis])<eps) {
            if (fabs(o[axis])>e[axis]) return 1e9;
            continue;
        }
        const double a=(-e[axis]-o[axis])/d[axis], b=(e[axis]-o[axis])/d[axis];
        const double entry=fmin(a,b);
        if (entry>lo) {
            lo=entry;
            const double sign=d[axis]>0 ? -1. : 1.;
            normal={axis==0 ? sign : 0., axis==1 ? sign : 0., axis==2 ? sign : 0.};
        }
        hi=fmin(hi,fmax(a,b));
        if (lo>hi) return 1e9;
    }
    return lo;
}

OPTICS void box(DecorHit& hit,Ray ray,Vec center,Vec half,Vec color) {
    Vec normal{};
    const double t=boxDistance(ray,center,half,normal);
    if (t>eps && t<hit.t) hit={t,normal,color};
}

OPTICS Vec decor(Ray ray,double wallDistance,bool& found) {
    DecorHit hit{wallDistance,{},{}};
    Vec n{};
    const Vec teal{.095,.51,.51}, deepTeal{.034,.32,.35}, coral{.89,.205,.14};
    const Vec honey{.89,.48,.105}, wood{.47,.24,.11}, cream{.89,.73,.48};
    // Upholstered loveseat and cushions, under the window.
    if (boxDistance(ray,{-.73,-.52,-2.88},{1.09,.57,.53},n)<hit.t) {
        ellipsoid(hit,ray,{-.73,-.78,-2.90},{1.04,.205,.40},deepTeal);
        ellipsoid(hit,ray,{-.73,-.42,-3.14},{1.04,.44,.185},teal);
        for (double side : {-1.,1.}) {
            ellipsoid(hit,ray,{-.73+side*.89,-.55,-2.82},{.18,.255,.39},deepTeal);
            ellipsoid(hit,ray,{-.73+side*.39,-.63,-2.74},{.43,.13,.34},teal);
            box(hit,ray,{-.73+side*.73,-1.00,-2.74},{.065,.08,.065},wood);
        }
        ellipsoid(hit,ray,{-1.22,-.36,-2.94},{.27,.26,.12},coral);
        ellipsoid(hit,ray,{-.42,-.38,-2.93},{.23,.225,.12},honey);
    }
    // Round-topped side table, book stack and a small shaded lamp.
    if (boxDistance(ray,{1.43,-.27,-2.85},{.60,.83,.63},n)<hit.t) {
        ellipsoid(hit,ray,{1.43,-.42,-2.85},{.54,.074,.46},wood);
        for (double x : {1.12,1.74}) for (double z : {-3.12,-2.58})
            box(hit,ray,{x,-.77,z},{.048,.29,.048},wood);
        box(hit,ray,{1.27,-.34,-2.66},{.23,.026,.13},coral);
        box(hit,ray,{1.24,-.305,-2.67},{.18,.018,.10},cream);
        ellipsoid(hit,ray,{1.61,-.325,-2.98},{.15,.04,.14},teal);
        ellipsoid(hit,ray,{1.61,-.14,-2.98},{.038,.20,.038},teal);
        ellipsoid(hit,ray,{1.61,.11,-2.98},{.25,.21,.24},cream);
    }
    // Toy train on the rug. A blue smokestack and yellow wheels mark its orientation.
    if (boxDistance(ray,{.55,-.86,-1.67},{.64,.23,.29},n)<hit.t) {
        box(hit,ray,{.59,-.975,-1.67},{.42,.056,.17},deepTeal);
        ellipsoid(hit,ray,{.39,-.89,-1.67},{.27,.134,.136},coral);
        box(hit,ray,{.78,-.875,-1.67},{.18,.147,.15},honey);
        ellipsoid(hit,ray,{.77,-.72,-1.67},{.205,.072,.174},coral);
        ellipsoid(hit,ray,{.26,-.79,-1.67},{.056,.11,.056},deepTeal);
        for (double x : {.29,.53,.81}) for (double z : {-1.825,-1.515})
            ellipsoid(hit,ray,{x,-1.005,z},{.073,.073,.037},honey);
    }
    // A striped ball and three building blocks.
    if (boxDistance(ray,{-1.16,-.88,-1.65},{.60,.23,.47},n)<hit.t) {
        const Vec ball{-1.37,-.865,-1.52};
        const double previous=hit.t;
        ellipsoid(hit,ray,ball,{.215,.215,.215},coral);
        if (hit.t<previous) {
            const Vec p=ray.p+ray.d*hit.t-ball;
            if (fabs(dot(p,{.42,.82,.36}))<.058)
                hit.color=cream;
        }
        box(hit,ray,{-.92,-.985,-1.77},{.095,.095,.095},teal);
        box(hit,ray,{-.67,-.99,-1.89},{.085,.09,.085},honey);
        box(hit,ray,{-.89,-.807,-1.78},{.083,.083,.083},coral);
    }
    found=hit.t<wallDistance;
    if (!found) return {};
    const double lit=.53+.42*fmax(0.,dot(hit.normal,{-.38,.83,.406}));
    const double rimLight=.1*fmax(0.,dot(hit.normal,{.58,.35,-.73}));
    return hit.color*lit+Vec{.24,.33,.43}*rimLight;
}
