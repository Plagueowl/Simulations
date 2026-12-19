#pragma once
#include "Solver.h"
void report(std::ostream& out){
    auto& q=sim.stats;
    out<<cfg.scene<<"  t "<<sim.seconds()<<"  T "<<q.minT<<" "<<q.meanT<<" "<<q.maxT
       <<"  rms "<<q.rms<<"  peak "<<q.peak<<"  div "<<q.div<<"  curl "<<q.rmsCurl
       <<"  dye "<<q.dye<<" mu "<<q.minMu<<" "<<q.maxMu<<"  meanP "<<q.meanP<<std::endl;
}
void solverChecks(std::ostream& out,int cycles){
    out<<glGetString(GL_RENDERER)<<std::endl;
    auto start=Clock::now();
    cfg.pick(4);sim.reset();sim.advance(12,false);sim.observe();report(out);
    check(sim.stats.rms<1.e-6&&abs(sim.stats.meanT-20)<.001,"Still tank");
    for(auto v:std::array<std::pair<double,double>,3>{{{20,1.002},{40,.653},{60,.466}}}){
        cfg.base=v.first;sim.reset();sim.observe();
        auto pt=sim.at(.5,.5);
        check(abs(1000*pt.mu-v.second)<.012&&abs(pt.mu*pt.fluidity()-1.)<1.e-6,"Water fit or fluidity");
    }
    cfg.pick(4);cfg.g=0;sim.reset();
    sim.brush(2,.5,.5,.5,.5);sim.observe();auto before=sim.stats;
    sim.advance(48,false);sim.observe();report(out);
    check(sim.stats.maxT<before.maxT&&abs(sim.stats.meanT-before.meanT)<.001,"Diffusion and heat balance");
    cfg.pick(4);sim.reset();sim.brush(2,.5,.45,.5,.45);
    sim.advance(26,false);sim.observe();
    check(sim.at(.5,.45).v>0,"Buoyancy must lift hot liquid");
    cfg.pick(4);cfg.g=0;sim.reset();sim.brush(0,.5,.5,.5,.5,.12,.06);sim.observe();
    double div0=sim.stats.div;
    sim.pressure();sim.dirty=true;sim.observe();
    out<<"Projection divergence "<<div0<<" -> "<<sim.stats.div<<std::endl;
    check(sim.stats.div<.25*div0,"Divergence reduction");
    double rms[2]{};
    for(int i=0;i<2;i++){
        cfg.pick(4);cfg.l.mu=i?400:1;sim.reset();sim.brush(0,.4,.4,.4,.4,.14,-.03);
        sim.advance(80,false);sim.observe();rms[i]=sim.stats.rms;
    }
    out<<"RMS speed, thin and thick "<<rms[0]<<" "<<rms[1]<<std::endl;
    check(rms[1]<.8*rms[0],"Viscosity damping");
    // A sealed divider must keep dye and heat on one side even with stirring.
    cfg.pick(4);cfg.radius=5;
    sim.reset();sim.brush(4,.5,0.,.5,1.);cfg.radius=25;
    sim.brush(1,.428,.45,.428,.45);sim.brush(2,.428,.45,.428,.45);
    sim.brush(0,.428,.45,.428,.45,.24,.09);sim.advance(160,false);sim.observe();
    double leak=0;
    for(int y=0;y<ny;y++)for(int x=nx/2+6;x<nx;x++){
        int i=x+y*nx;
        leak+=sim.inkField[i].z+abs(sim.flow[i].z-20.);
    }
    out<<"Sealed wall, total dye and temperature leak "<<leak<<std::endl;
    check(leak<.01,"Transport across wall");
    // Shear thinning and thickening must change the measured viscosity at fixed velocity.
    cfg.pick(4);cfg.variable=false;cfg.l.mu=35.;sim.reset();
    sim.brush(0,.53,.51,.53,.51,.18,.08);
    for(double n:{.4,1.,1.3}){
        cfg.l.n=n;sim.dirty=true;sim.observe();
        auto pt=sim.at(.54,.51);
        check(pt.shear>1.&&abs(pt.mu-cfg.mu(pt.temp,pt.shear))<.00001,"Shear law");
        check(n<1.?pt.mu<.035:n>1.?pt.mu>.035:abs(pt.mu-.035)<1.e-6,"Index effect");
    }
    cfg.pick(1);cfg.l={750.,1000.,1.3,2.8,5.,1200.,.001};cfg.diff=10.;
    cfg.hot=95;cfg.cold=5;cfg.g=19.62;
    sim.reset();cfg.radius=4.;
    sim.brush(4,.366,.56,.513,.278);sim.brush(4,.29,.46,.362,.71);
    sim.advance(240,false);sim.observe();report(out);
    check(sim.stats.peak<1.&&sim.stats.minMu>=.000149&&sim.stats.maxMu<=1.501,"Extreme material");
    for(int scene=0;scene<4;scene++){
        cfg.pick(scene);sim.reset();
        for(int j=0;j<cycles;j++){
            sim.advance(80,false);sim.observe();report(out);
            check(sim.stats.peak<1.&&sim.stats.minT>=4.99&&sim.stats.maxT<=95.01,"Field range");
        }
        if(scene==2)check(sim.at(.39,.5).blocked&&sim.at(.39,.5).speed()==0.,"Obstacle");
    }
    check(glGetError()==GL_NO_ERROR,"Graphics error during tests");
    out<<"Passed in "<<std::chrono::duration<double>(Clock::now()-start).count()<<" seconds"<<std::endl;
}
