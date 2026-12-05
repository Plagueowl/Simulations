#pragma once
#include <vector_types.h>
#include <optix.h>

enum MaterialKind : unsigned { Diffuse, Conductor, Glass, Emitter };
struct Material {
    float3 color;
    float roughness;
    float ior;
    MaterialKind kind;
};
struct TriangleData {
    float3 normal;
    float3 center;
    unsigned material;
    unsigned smooth;
};
struct Camera {
    float3 eye, forward, right, up;
    float halfHeight, aperture, focus;
};
struct AreaLight {
    float3 corner, edgeU, edgeV, normal, emission;
    float area;
};
struct Params {
    OptixTraversableHandle scene;
    const TriangleData *triangles;
    const Material *materials;
    float4 *film;
    unsigned *pixels;
    const float4 *display;
    Camera camera;
    AreaLight light;
    unsigned width, height, sample, bounces, pass;
    float exposure;
};
