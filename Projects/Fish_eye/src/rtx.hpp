#pragma once
#include <cuda.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

class RtxRenderer {
    CUcontext context=nullptr;
    CUmodule module=nullptr;
    CUfunction kernel=nullptr;
    CUdeviceptr bowl=0, retina=0, labels=0;
    int width,height;
    std::string gpu;

    static void expect(CUresult result,const char* operation) {
        if (result==CUDA_SUCCESS) return;
        const char* detail=nullptr;
        cuGetErrorString(result,&detail);
        throw std::runtime_error(std::string(operation)+": "+(detail ? detail : "CUDA error"));
    }

public:
    RtxRenderer(int w,int h,const std::filesystem::path& path):width(w),height(h) {
        try {
            expect(cuInit(0),"Initialize CUDA");
            int count=0;
            expect(cuDeviceGetCount(&count),"Count CUDA devices");
            CUdevice device{};
            for (int i=0;i<count;++i) {
                expect(cuDeviceGet(&device,i),"Select CUDA device");
                char name[256]{};
                expect(cuDeviceGetName(name,sizeof(name),device),"Read CUDA device name");
                if (std::string(name).find("RTX")!=std::string::npos) { gpu=name; break; }
            }
            if (gpu.empty()) throw std::runtime_error("No NVIDIA RTX device was found.");
            expect(cuCtxCreate(&context,0,device),"Create RTX context");
            std::ifstream input(path,std::ios::binary);
            if (!input) throw std::runtime_error("Cannot open rtx_kernel.ptx next to FishEye.exe.");
            const std::string ptx{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
            expect(cuModuleLoadData(&module,ptx.c_str()),"Load RTX kernel PTX");
            expect(cuModuleGetFunction(&kernel,module,"renderImages"),"Find RTX render kernel");
            expect(cuMemAlloc(&bowl,w*h*4),"Allocate bowl image");
            expect(cuMemAlloc(&retina,w*h*4),"Allocate retina image");
            expect(cuMemAlloc(&labels,w*h),"Allocate ray classifications");
        } catch (...) {
            if (context) cuCtxDestroy(context);
            throw;
        }
    }
    RtxRenderer(const RtxRenderer&)=delete;
    RtxRenderer& operator=(const RtxRenderer&)=delete;
    ~RtxRenderer() { if (context) cuCtxDestroy(context); }

    const std::string& name() const { return gpu; }
    void render(double x,double y,double yaw,double pitch,int flat,double focus,int samples,int mode,
                void* bowlPixels,void* retinaPixels,void* classes) {
        void* args[]={&bowl,&retina,&labels,&width,&height,&x,&y,&yaw,&pitch,&flat,&focus,&samples,&mode};
        expect(cuLaunchKernel(kernel,(width+15)/16,(height+7)/8,1,16,8,1,0,nullptr,args,nullptr),
               "Launch RTX ray tracing");
        expect(cuMemcpyDtoH(bowlPixels,bowl,width*height*4),"Read RTX bowl image");
        expect(cuMemcpyDtoH(retinaPixels,retina,width*height*4),"Read RTX retinal image");
        expect(cuMemcpyDtoH(classes,labels,width*height),"Read RTX ray classifications");
    }
};
