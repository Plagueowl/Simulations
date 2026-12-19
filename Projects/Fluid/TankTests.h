#pragma once
#include "Tank.h"
namespace water {
void tests(std::ostream& out,int frames){
    auto start=Clock::now();
    for(int scene:{3,0,4,1,2}){
        double range=0.;int spray=0;
        pool.choose(scene==4?3:scene);
        if(scene==4)pool.release();
        for(int k=0;k<frames;k++){
            pool.advance(40);
            range=std::max(range,pool.crest-pool.trough);
            spray=std::max(spray,pool.airborne);
            check(pool.maxV<5.&&pool.trough>=0&&pool.crest<=56.&&pool.kg()>0&&pool.meanT<=100.1,
                  "3D liquid out of range");
            out<<scene<<" t="<<pool.time()<<" water "<<pool.trough<<" -> "<<pool.crest
               <<" drop="<<pool.airborne<<" speed="<<pool.maxV<<" T="<<pool.meanT<<" vapour g="<<pool.steam*1000.;
            if(!pool.items.empty()){
                auto& b=pool.items.front();
                out<<" body "<<b.pos.x<<","<<b.pos.y<<","<<b.pos.z<<" V="<<b.vel.y<<" wet="<<b.wet;
            }
            out<<std::endl;
        }
        pool.prepare();
        if(scene==3)check(range<.1&&pool.maxV<.01&&pool.steam==0,"Still water must stay flat");
        if(scene==0){
            check(spray>10&&pool.items[0].pos.y<6.2&&range>1.,"Impact, spray and sinking");
            check(abs(pool.impact-sqrt(2*pool.gravity*pool.drop*cell))<.14,"Entry speed");
            if(pool.time()>3.)check(abs((pool.crest+pool.trough)*.5-pool.height())<1.1,"Water level drift");
        }
        if(scene==4)check(pool.items[0].pos.y>12&&pool.items[0].wet<.96,"Wood must resurface");
        if(scene==1)check(range>2.,"Paddle wave");
        if(scene==2){
            double energy=pool.time()*pool.power*1000.;
            check(abs(pool.steam*2257000.-energy)<.045*energy&&pool.sparks.size()>15,"Latent heat and bubbles");
            pool.heater=false;double v0=pool.steam;
            pool.advance(40);check(abs(pool.steam-v0)<.00001,"Heater switch");
        }
    }
    pool.choose(3);pool.heater=true;pool.advance(120);
    check(pool.peakT>pool.meanT+.04&&pool.steam==0,"Local heating before boiling");
    pool.choose(3);pool.ripple(28,18);pool.advance(45);
    check(pool.crest-pool.trough>.25&&pool.maxV>.02,"Local ripple");
    pool.choose(3);pool.cube=true;pool.aimX=24;
    check(pool.release(),"Release wooden cube");
    pool.aimX=42;pool.cube=false;pool.material=3;pool.density=7850;
    check(pool.release(),"Release steel ball");pool.advance(620);
    check(pool.items[0].pos.y>12&&pool.items[1].pos.y<6.2,"Two objects");
    pool.choose(3);pool.level=23;pool.radius=3.;pool.viscosity=1000;pool.gravity=18;pool.reset();
    for(int j=0;j<maxBodies;j++){
        pool.aimX=10+14*(j%4);pool.aimZ=7+13*(j/4);pool.cube=j%2!=0;
        check(pool.release(),"Object capacity");
    }
    check(!pool.release(),"Object limit");
    pool.advance(180);check(pool.kg()>0&&pool.crest<56,"Crowded tank");
    pool.prepare();check(!glGetError(),"3D GL errors");
    out<<"Elapsed "<<std::chrono::duration<double>(Clock::now()-start).count()<<" seconds"<<std::endl;
}
}
