#include "eye.hpp"

__device__ unsigned int encodeChannel(double c) {
    return static_cast<unsigned int>(255*pow(fmin(1.,fmax(0.,c)),1/2.2)+.5);
}
__device__ unsigned int pack(Vec c) {
    return (encodeChannel(c.x)<<16)|(encodeChannel(c.y)<<8)|encodeChannel(c.z);
}

extern "C" __global__ void renderImages(unsigned int* bowl,unsigned int* retina,
        unsigned char* classification,int width,int height,double offset,double depth,
        double yaw,double pitch,int flat,double focus,int samples,int mode) {
    const int x=blockIdx.x*blockDim.x+threadIdx.x;
    const int y=blockIdx.y*blockDim.y+threadIdx.y;
    if (x>=width || y>=height) return;
    const int i=y*width+x;
    Vec origin{offset,depth,0}, direction{}, opticalAxis{};
    Vec tangent{cos(yaw),0,sin(yaw)};
    if (mode) {
        const double azimuth=(2*(x+.5)/width-1)*pi;
        const double elevation=(1-2*(y+.5)/height)*(65*pi/180);
        const BinocularRay view=binocularRay(origin,azimuth,elevation,yaw,pitch,mode);
        if (!view.visible) {
            bowl[i]=retina[i]=0x221a30;
            classification[i]=4;
            return;
        }
        origin=view.origin;
        direction=view.direction;
        opticalAxis=view.opticalAxis;
        tangent=view.tangent;
    } else {
        direction=lookDirection((x+.5-width/2.)*2.65/width,
                                (height/2.-y-.5)*2.65/width,yaw,pitch);
    }
    const Ray ray{origin,direction,Water};
    bowl[i]=pack(radiance(ray,flat!=0));
    retina[i]=pack(retinalRadiance(origin,direction,tangent,flat!=0,focus,samples,
                                  opticalAxis,mode ? retinaTransverse : 1.));
    classification[i]=static_cast<unsigned char>(classify(ray,flat!=0));
}
