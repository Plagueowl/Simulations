#pragma once
namespace mapcapture {
void record(){
    using namespace water;
    auto gen=glProc<void(APIENTRY *)(GLsizei,GLuint*)>("glGenQueries");
    auto result=glProc<void(APIENTRY *)(GLuint,GLenum,unsigned long long*)>("glGetQueryObjectui64v");
    query=glProc<decltype(query)>("glQueryCounter");
    for(auto& q:queries)gen(marks,q);
    pool.init(project/L"build");pool.choose(0);
    pool.advance(98);
    render3();glFinish(); // compile and draw once before recording
    for(int i=0;i<frames;i++){
        frame=i;
        auto begin=Clock::now();
        pool.step();render3();stamp(15);
        hostMicros[i]=std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
    }
    frame=-1;
    glFinish();
    std::ofstream csv("times.csv");
    csv<<"step,P1,P2,P3,P4,P5,P6,P7,P8,P13,P9,P10,P11,water,overlay,cpuRead,cpuSubmit\n";
    for(int f=0;f<frames;f++){
        unsigned long long t[marks]{};
        for(int j=0;j<marks;j++)result(queries[f][j],0x8866,&t[j]);
        csv<<99+f;
        for(int j=1;j<marks;j++){
            if(j==10)continue; // readback gap has its own host clock
            check(t[j]>=t[j-1],"GPU clock order");
            csv<<','<<double(t[j]-t[j-1])*.001;
        }
        csv<<','<<readMicros[f]<<','<<hostMicros[f]<<'\n';
    }
    saveFrame(L"impact.bmp");
    // A separate read AFTER measurement. The real step only reads the small
    // statistics buffer. Find an actual high parcel to follow next tick.
    std::vector<Vec4> waterData(size_t(pool.count)*2);
    gpu.barrier(0x200);
    gpu.bind(0x90D2,pool.storage[0]);
    pool.readBack(0x90D2,0,waterData.size()*sizeof(Vec4),waterData.data());
    int high=0;
    for(int i=1;i<pool.count;i++)if(waterData[2*i].y>waterData[2*high].y)high=i;
    std::ofstream meta("run.json");
    auto v4=[&](Vec4 v){meta<<"["<<v.x<<","<<v.y<<","<<v.z<<","<<v.w<<"]";};
    meta<<std::setprecision(10)<<"{\"gpu\":\""<<glGetString(GL_RENDERER)<<"\",\"gl\":\""<<glGetString(GL_VERSION)
        <<"\",\"parcel\":"<<high<<",\"p\":";v4(waterData[high*2]);
    meta<<",\"v\":";v4(waterData[high*2+1]);
    meta<<",\"clock\":"<<pool.time()<<",\"step\":"<<pool.ticks<<",\"screen\":["<<windowW<<","<<windowH
        <<"],\"viewport\":["<<int(round(tw3*pixel))<<","<<int(round(th3*pixel))
        <<"],\"bodies\":"<<pool.items.size()<<",\"spray\":"<<pool.airborne<<",\"parcels\":"<<pool.count
        <<",\"statsBytes\":"<<sizeof(pool.stat)<<",\"stepSeconds\":"<<water::stepTime<<"}";
    check(!glGetError(),"OpenGL query failed");
}
}
