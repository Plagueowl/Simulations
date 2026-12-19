#pragma once
// This header is compiled into a disposable copy of Fluid only.
namespace mapcapture {
constexpr int frames=21, marks=16;
GLuint queries[frames][marks]{};
int frame=-1;
double readMicros[frames]{},hostMicros[frames]{};
Clock::time_point readStart;
void (APIENTRY *query)(GLuint,GLenum)=nullptr;
void stamp(int k){
    if(frame>=0)query(queries[frame][k],0x8E28); // GL_TIMESTAMP
}
void beforeRead(){ if(frame>=0)readStart=Clock::now(); }
void afterRead(){
    if(frame>=0)readMicros[frame]=std::chrono::duration<double,std::micro>(Clock::now()-readStart).count();
}
}
