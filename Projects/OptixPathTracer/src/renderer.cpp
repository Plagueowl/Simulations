#include "renderer.h"
#include <cuda.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>
#include <optix_stack_size.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
void check(CUresult result, const char *operation) {
    if (result == CUDA_SUCCESS)
        return;
    const char *name = nullptr, *message = nullptr;
    cuGetErrorName(result, &name);
    cuGetErrorString(result, &message);
    throw std::runtime_error(std::string(operation) + " failed: " + (name ? name : "CUDA error") +
                             " - " + (message ? message : ""));
}
void check(OptixResult result, const char *operation, const char *log = "") {
    if (result == OPTIX_SUCCESS)
        return;
    throw std::runtime_error(std::string(operation) + " failed: " + optixGetErrorName(result) +
                             " " + log);
}
#define CUDA(call) check((call), #call)
#define OPTIX(call) check((call), #call)

struct Buffer {
    CUdeviceptr ptr = 0;
    ~Buffer() {
        release();
    }
    Buffer() = default;
    Buffer(const Buffer &) = delete;
    Buffer &operator=(const Buffer &) = delete;
    void release() noexcept {
        if (ptr)
            cuMemFree(ptr);
        ptr = 0;
    }
    void allocate(std::size_t bytes) {
        release();
        CUDA(cuMemAlloc(&ptr, bytes));
    }
    template <class T> void upload(const T *data, std::size_t count) {
        allocate(count * sizeof(T));
        CUDA(cuMemcpyHtoD(ptr, data, count * sizeof(T)));
    }
    template <class T> T *as() const {
        return reinterpret_cast<T *>(ptr);
    }
};
float3 v(float x, float y, float z) {
    return {x, y, z};
}
float3 add(float3 a, float3 b) {
    return v(a.x + b.x, a.y + b.y, a.z + b.z);
}
float3 scale(float3 a, float s) {
    return v(a.x * s, a.y * s, a.z * s);
}
float3 sub(float3 a, float3 b) {
    return add(a, scale(b, -1));
}
float3 cross(float3 a, float3 b) {
    return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
float dot(float3 a, float3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
float3 unit(float3 a) {
    return scale(a, 1 / std::sqrt(dot(a, a)));
}

struct Scene {
    std::vector<float3> vertices;
    std::vector<TriangleData> triangles;
    std::vector<Material> materials = {
        {v(.71f, .71f, .68f), 0, 1, Diffuse},  {v(.62f, .08f, .045f), 0, 1, Diffuse},
        {v(.055f, .36f, .25f), 0, 1, Diffuse}, {v(.94f, .60f, .31f), .22f, 1, Conductor},
        {v(.98f, .995f, 1), 0, 1.5f, Glass},   {v(.06f, .21f, .49f), 0, 1, Diffuse},
        {v(15, 13.8f, 11.9f), 0, 1, Emitter},  {v(.18f, .21f, .24f), 0, 1, Diffuse},
    };
    AreaLight light{v(-.95f, 3.46f, -.9f), v(1.9f, 0, 0),      v(0, 0, 1.55f),
                    v(0, -1, 0),           materials[6].color, 1.9f * 1.55f};

    void triangle(float3 a, float3 b, float3 c, unsigned material) {
        vertices.insert(vertices.end(), {a, b, c});
        triangles.push_back({unit(cross(sub(b, a), sub(c, a))), v(0, 0, 0), material, 0});
    }
    void quad(float3 a, float3 b, float3 c, float3 d, unsigned material) {
        triangle(a, b, c, material);
        triangle(a, c, d, material);
    }
    void sphere(float3 center, float radius, unsigned material) {
        constexpr unsigned rows = 48, columns = 96;
        constexpr float pi = 3.14159265359f;
        const auto point = [&](unsigned i, unsigned j) {
            if (i == 0)
                return add(center, v(0, radius, 0));
            if (i == rows)
                return add(center, v(0, -radius, 0));
            const float theta = pi * i / rows, phi = 2 * pi * (j % columns) / columns;
            return add(center, scale(v(std::sin(theta) * std::cos(phi), std::cos(theta),
                                       std::sin(theta) * std::sin(phi)),
                                     radius));
        };
        const auto face = [&](float3 a, float3 b, float3 c) {
            if (dot(cross(sub(b, a), sub(c, a)), sub(a, center)) < 0)
                std::swap(b, c);
            triangle(a, b, c, material);
            triangles.back().center = center;
            triangles.back().smooth = 1;
        };
        for (unsigned i = 0; i < rows; ++i) {
            for (unsigned j = 0; j < columns; ++j) {
                const float3 a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1),
                             d = point(i, j + 1);
                if (i + 1 < rows)
                    face(a, b, c);
                if (i > 0)
                    face(a, c, d);
            }
        }
    }
    void box(float3 a, float3 b, unsigned material) {
        const float3 p = v(b.x, a.y, a.z), q = v(b.x, a.y, b.z), r = v(a.x, a.y, b.z);
        const float3 s = v(a.x, b.y, a.z), t = v(b.x, b.y, a.z), u = v(a.x, b.y, b.z);
        quad(a, p, t, s, material);
        quad(p, q, b, t, material);
        quad(q, r, u, b, material);
        quad(r, a, s, u, material);
        quad(s, t, b, u, material);
        quad(a, r, q, p, material);
    }
    Scene() {
        quad(v(-2.55f, 0, -2.6f), v(2.55f, 0, -2.6f), v(2.55f, 0, 3.8f), v(-2.55f, 0, 3.8f), 0);
        quad(v(-2.55f, 0, -2.6f), v(2.55f, 0, -2.6f), v(2.55f, 3.5f, -2.6f), v(-2.55f, 3.5f, -2.6f),
             0);
        quad(v(-2.55f, 0, -2.6f), v(-2.55f, 0, 3.8f), v(-2.55f, 3.5f, 3.8f), v(-2.55f, 3.5f, -2.6f),
             1);
        quad(v(2.55f, 0, -2.6f), v(2.55f, 0, 3.8f), v(2.55f, 3.5f, 3.8f), v(2.55f, 3.5f, -2.6f), 2);
        quad(v(-2.55f, 3.5f, -2.6f), v(2.55f, 3.5f, -2.6f), v(2.55f, 3.5f, 3.8f),
             v(-2.55f, 3.5f, 3.8f), 0);
        const auto a = light.corner, b = add(a, light.edgeU), d = add(a, light.edgeV);
        quad(a, b, add(b, light.edgeV), d, 6);
        box(v(-1.95f, 0, -1.25f), v(-.38f, .43f, .28f), 7);
        sphere(v(-1.17f, 1.13f, -.48f), .7f, 3);
        sphere(v(.83f, .83f, .26f), .83f, 4);
        sphere(v(.27f, .47f, -1.53f), .47f, 5);
        sphere(v(-.6f, .34f, 1.18f), .34f, 5);
    }
};

Camera camera(const View &view) {
    const float3 target = v(0, 1.61f, -.05f);
    const float c = std::cos(view.pitch);
    const float3 eye =
        add(target, scale(v(std::sin(view.yaw) * c, std::sin(view.pitch), std::cos(view.yaw) * c),
                          view.distance));
    const float3 forward = unit(sub(target, eye));
    const float3 right = unit(cross(forward, v(0, 1, 0)));
    return {eye, forward, right, cross(right, forward), .342f, view.aperture, view.focus};
}

template <class Data> struct alignas(OPTIX_SBT_RECORD_ALIGNMENT) Record {
    char header[OPTIX_SBT_RECORD_HEADER_SIZE];
    Data data;
};

struct Context {
    CUcontext cuda = nullptr;
    CUdevice device = 0;
    OptixDeviceContext optix = nullptr;
    CUstream stream = nullptr;
    CUevent start = nullptr, stop = nullptr;
    void *launchStaging = nullptr;
    ~Context() {
        if (launchStaging)
            cuMemFreeHost(launchStaging);
        if (stop)
            cuEventDestroy(stop);
        if (start)
            cuEventDestroy(start);
        if (stream)
            cuStreamDestroy(stream);
        if (optix)
            optixDeviceContextDestroy(optix);
        if (cuda) {
            cuCtxSetCurrent(nullptr);
            cuDevicePrimaryCtxRelease(device);
        }
    }
};
}

struct Renderer::Impl {
    Context context;
    OptixModule module = nullptr;
    OptixProgramGroup raygen = nullptr, miss = nullptr, hit = nullptr;
    OptixPipeline pipeline = nullptr;
    OptixDenoiser denoiser = nullptr;
    OptixDenoiserSizes denoiseSizes{};
    OptixShaderBindingTable sbt{};
    Buffer vertices, triangles, materials, gas, launchBuffer, rayRecord, missRecord, hitRecord;
    Buffer film, display, image, state, scratch;
    Params params{};
    RenderStats stats;
    std::vector<unsigned> pixels;

    void initialize(const std::filesystem::path &path) {
        CUDA(cuInit(0));
        int count = 0;
        CUDA(cuDeviceGetCount(&count));
        if (!count)
            throw std::runtime_error("No CUDA device found.");
        CUdevice best = 0;
        std::size_t bestMemory = 0;
        for (int i = 0; i < count; ++i) {
            CUdevice device;
            std::size_t memory = 0;
            CUDA(cuDeviceGet(&device, i));
            CUDA(cuDeviceTotalMem(&memory, device));
            if (memory > bestMemory) {
                best = device;
                bestMemory = memory;
            }
        }
        context.device = best;
        CUDA(cuDevicePrimaryCtxRetain(&context.cuda, best));
        CUDA(cuCtxSetCurrent(context.cuda));
        CUDA(cuStreamCreate(&context.stream, CU_STREAM_NON_BLOCKING));
        CUDA(cuEventCreate(&context.start, CU_EVENT_DEFAULT));
        CUDA(cuEventCreate(&context.stop, CU_EVENT_DEFAULT));
        OPTIX(optixInit());
        OptixDeviceContextOptions options{};
        OPTIX(optixDeviceContextCreate(context.cuda, &options, &context.optix));
        createPipeline(path);
        createScene();
        launchBuffer.allocate(sizeof(Params));
        CUDA(cuMemAllocHost(&context.launchStaging, sizeof(Params)));
        OptixDenoiserOptions denoiseOptions{};
        OPTIX(optixDenoiserCreate(context.optix, OPTIX_DENOISER_MODEL_KIND_AOV, &denoiseOptions,
                                  &denoiser));
    }
    ~Impl() {
        if (context.stream)
            cuStreamSynchronize(context.stream);
        if (denoiser)
            optixDenoiserDestroy(denoiser);
        if (pipeline)
            optixPipelineDestroy(pipeline);
        if (hit)
            optixProgramGroupDestroy(hit);
        if (miss)
            optixProgramGroupDestroy(miss);
        if (raygen)
            optixProgramGroupDestroy(raygen);
        if (module)
            optixModuleDestroy(module);
    }

    void createPipeline(const std::filesystem::path &path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open path_tracer.ptx beside the executable.");
        const std::string ptx{std::istreambuf_iterator<char>(input), {}};
        OptixModuleCompileOptions mc{};
        OptixPipelineCompileOptions pc{};
        pc.traversableGraphFlags = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_GAS;
        pc.numPayloadValues = 2;
        pc.numAttributeValues = 2;
        pc.pipelineLaunchParamsVariableName = "params";
#if OPTIX_VERSION >= 90100
        pc.pipelineLaunchParamsSizeInBytes = sizeof(Params);
#endif
        pc.usesPrimitiveTypeFlags = OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE;
        char log[8193]{};
        std::size_t size = sizeof(log) - 1;
        check(
            optixModuleCreate(context.optix, &mc, &pc, ptx.data(), ptx.size(), log, &size, &module),
            "optixModuleCreate", log);
        OptixProgramGroupOptions pgOptions{};
        const auto create = [&](const OptixProgramGroupDesc &d, OptixProgramGroup &group) {
            size = sizeof(log) - 1;
            log[0] = 0;
            check(optixProgramGroupCreate(context.optix, &d, 1, &pgOptions, log, &size, &group),
                  "optixProgramGroupCreate", log);
        };
        OptixProgramGroupDesc d{};
        d.kind = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
        d.raygen.module = module;
        d.raygen.entryFunctionName = "__raygen__frame";
        create(d, raygen);
        d = {};
        d.kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
        d.miss.module = module;
        d.miss.entryFunctionName = "__miss__empty";
        create(d, miss);
        d = {};
        d.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
        d.hitgroup.moduleCH = module;
        d.hitgroup.entryFunctionNameCH = "__closesthit__surface";
        create(d, hit);

        const OptixProgramGroup groups[]{raygen, miss, hit};
        OptixPipelineLinkOptions link{};
        link.maxTraceDepth = 1;
        size = sizeof(log) - 1;
        log[0] = 0;
        check(optixPipelineCreate(context.optix, &pc, &link, groups, 3, log, &size, &pipeline),
              "optixPipelineCreate", log);
        OptixStackSizes stack{};
        for (const auto group : groups)
            OPTIX(optixUtilAccumulateStackSizes(group, &stack, pipeline));
        unsigned traversal = 0, direct = 0, continuation = 0;
        OPTIX(optixUtilComputeStackSizes(&stack, 1, 0, 0, &traversal, &direct, &continuation));
        OPTIX(optixPipelineSetStackSize(pipeline, traversal, direct, continuation, 1));

        Record<unsigned> ray{}, background{}, surface{};
        OPTIX(optixSbtRecordPackHeader(raygen, &ray));
        OPTIX(optixSbtRecordPackHeader(miss, &background));
        OPTIX(optixSbtRecordPackHeader(hit, &surface));
        rayRecord.upload(&ray, 1);
        missRecord.upload(&background, 1);
        hitRecord.upload(&surface, 1);
        sbt.raygenRecord = rayRecord.ptr;
        sbt.missRecordBase = missRecord.ptr;
        sbt.missRecordStrideInBytes = sizeof(background);
        sbt.missRecordCount = 1;
        sbt.hitgroupRecordBase = hitRecord.ptr;
        sbt.hitgroupRecordStrideInBytes = sizeof(surface);
        sbt.hitgroupRecordCount = 1;
    }

    void createScene() {
        const Scene scene;
        vertices.upload(scene.vertices.data(), scene.vertices.size());
        triangles.upload(scene.triangles.data(), scene.triangles.size());
        materials.upload(scene.materials.data(), scene.materials.size());
        params.triangles = triangles.as<TriangleData>();
        params.materials = materials.as<Material>();
        params.light = scene.light;
        OptixBuildInput input{};
        input.type = OPTIX_BUILD_INPUT_TYPE_TRIANGLES;
        const unsigned flags = OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT;
        input.triangleArray.vertexFormat = OPTIX_VERTEX_FORMAT_FLOAT3;
        input.triangleArray.numVertices = static_cast<unsigned>(scene.vertices.size());
        input.triangleArray.vertexStrideInBytes = sizeof(float3);
        input.triangleArray.vertexBuffers = &vertices.ptr;
        input.triangleArray.flags = &flags;
        input.triangleArray.numSbtRecords = 1;
        OptixAccelBuildOptions options{};
        options.buildFlags = OPTIX_BUILD_FLAG_PREFER_FAST_TRACE;
        options.operation = OPTIX_BUILD_OPERATION_BUILD;
        OptixAccelBufferSizes sizes{};
        OPTIX(optixAccelComputeMemoryUsage(context.optix, &options, &input, 1, &sizes));
        Buffer temp;
        temp.allocate(sizes.tempSizeInBytes);
        gas.allocate(sizes.outputSizeInBytes);
        CUDA(cuCtxSynchronize());
        OPTIX(optixAccelBuild(context.optix, context.stream, &options, &input, 1, temp.ptr,
                              sizes.tempSizeInBytes, gas.ptr, sizes.outputSizeInBytes,
                              &params.scene, nullptr, 0));
        CUDA(cuStreamSynchronize(context.stream));
    }

    void launch(unsigned pass, bool timed = false) {
        params.pass = pass;
        std::memcpy(context.launchStaging, &params, sizeof(params));
        CUDA(cuMemcpyHtoDAsync(launchBuffer.ptr, context.launchStaging, sizeof(params),
                               context.stream));
        if (timed)
            CUDA(cuEventRecord(context.start, context.stream));
        OPTIX(optixLaunch(pipeline, context.stream, launchBuffer.ptr, sizeof(params), &sbt,
                          params.width, params.height, 1));
        if (timed)
            CUDA(cuEventRecord(context.stop, context.stream));
        CUDA(cuStreamSynchronize(context.stream));
    }
    OptixImage2D denoiseImage(const Buffer &buffer) const {
        OptixImage2D result{};
        result.data = buffer.ptr;
        result.width = params.width;
        result.height = params.height;
        result.pixelStrideInBytes = sizeof(float4);
        result.rowStrideInBytes = params.width * sizeof(float4);
        result.format = OPTIX_PIXEL_FORMAT_FLOAT4;
        return result;
    }
};

Renderer::Renderer(const std::filesystem::path &ptx) : impl_(std::make_unique<Impl>()) {
    impl_->initialize(ptx);
}
Renderer::~Renderer() = default;
void Renderer::resize(unsigned w, unsigned h) {
    if (!w || !h)
        throw std::invalid_argument("Image size must be positive.");
    auto &r = *impl_;
    const auto count = static_cast<std::size_t>(w) * h;
    r.film.allocate(count * sizeof(float4));
    r.display.allocate(count * sizeof(float4));
    r.image.allocate(count * sizeof(unsigned));
    r.pixels.assign(count, 0xff000000u);
    r.params.width = r.stats.width = w;
    r.params.height = r.stats.height = h;
    r.params.film = r.film.as<float4>();
    r.params.pixels = r.image.as<unsigned>();
    OPTIX(optixDenoiserComputeMemoryResources(r.denoiser, w, h, &r.denoiseSizes));
    r.state.allocate(r.denoiseSizes.stateSizeInBytes);
    r.scratch.allocate(r.denoiseSizes.withoutOverlapScratchSizeInBytes);
    OPTIX(optixDenoiserSetup(r.denoiser, r.context.stream, w, h, r.state.ptr,
                             r.denoiseSizes.stateSizeInBytes, r.scratch.ptr,
                             r.denoiseSizes.withoutOverlapScratchSizeInBytes));
    CUDA(cuStreamSynchronize(r.context.stream));
    reset();
    readMemory();
}
void Renderer::reset() {
    impl_->stats.samples = 0;
    impl_->stats.denoised = false;
}
void Renderer::render(const View &view) {
    auto &r = *impl_;
    r.params.sample = r.stats.samples;
    r.params.camera = camera(view);
    r.params.bounces = view.bounces;
    r.launch(0, true);
    CUDA(cuEventElapsedTime(&r.stats.gpuMs, r.context.start, r.context.stop));
    ++r.stats.samples;
}
void Renderer::present(const View &view, bool applyDenoiser) {
    auto &r = *impl_;
    if (!r.stats.samples)
        return;
    const bool denoise = view.denoise && applyDenoiser;
    if (denoise) {
        OptixDenoiserParams settings{};
        OptixDenoiserGuideLayer guides{};
        OptixDenoiserLayer layer{};
        layer.input = r.denoiseImage(r.film);
        layer.type = OPTIX_DENOISER_AOV_TYPE_BEAUTY;
        layer.output = r.denoiseImage(r.display);
        const auto scratchSize = r.denoiseSizes.withoutOverlapScratchSizeInBytes;
        OPTIX(optixDenoiserInvoke(r.denoiser, r.context.stream, &settings, r.state.ptr,
                                  r.denoiseSizes.stateSizeInBytes, &guides, &layer, 1, 0, 0,
                                  r.scratch.ptr, scratchSize));
        CUDA(cuStreamSynchronize(r.context.stream));
    }
    r.params.display = denoise ? r.display.as<float4>() : r.film.as<float4>();
    r.params.exposure = view.exposure;
    r.launch(1);
    CUDA(cuMemcpyDtoH(r.pixels.data(), r.image.ptr, r.pixels.size() * sizeof(unsigned)));
    r.stats.denoised = denoise;
}
void Renderer::readMemory() {
    CUDA(cuMemGetInfo(&impl_->stats.freeVram, &impl_->stats.totalVram));
}
const RenderStats &Renderer::stats() const {
    return impl_->stats;
}
const std::vector<unsigned> &Renderer::pixels() const {
    return impl_->pixels;
}
