#include <optix_device.h>
#include "shared.h"

extern "C" {
__constant__ Params params;
}

constexpr float pi = 3.14159265359f;
constexpr float epsilon = 0.0002f;

static __forceinline__ __device__ float3 splat(float a) {
    return make_float3(a, a, a);
}
static __forceinline__ __device__ float3 operator+(float3 a, float3 b) {
    return make_float3(a.x + b.x, a.y + b.y, a.z + b.z);
}
static __forceinline__ __device__ float3 operator-(float3 a, float3 b) {
    return make_float3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static __forceinline__ __device__ float3 operator*(float3 a, float b) {
    return make_float3(a.x * b, a.y * b, a.z * b);
}
static __forceinline__ __device__ float3 operator*(float3 a, float3 b) {
    return make_float3(a.x * b.x, a.y * b.y, a.z * b.z);
}
static __forceinline__ __device__ float dot(float3 a, float3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static __forceinline__ __device__ float3 cross(float3 a, float3 b) {
    return make_float3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static __forceinline__ __device__ float3 unit(float3 a) {
    return a * rsqrtf(dot(a, a));
}
static __forceinline__ __device__ float3 reflect(float3 d, float3 n) {
    return d - n * (2 * dot(d, n));
}
static __forceinline__ __device__ float maxChannel(float3 v) {
    return fmaxf(v.x, fmaxf(v.y, v.z));
}
static __forceinline__ __device__ unsigned hash(unsigned x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
static __forceinline__ __device__ float random(unsigned &state) {
    state = state * 747796405u + 2891336453u;
    unsigned word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return float((word ^ (word >> 22u)) >> 8) * 0x1p-24f;
}
static __forceinline__ __device__ float3 around(float3 n, float c, unsigned &state) {
    const float3 axis = fabsf(n.z) < 0.9f ? make_float3(0, 0, 1) : make_float3(0, 1, 0);
    const float3 x = unit(cross(axis, n)), y = cross(n, x);
    const float angle = 2 * pi * random(state), s = sqrtf(fmaxf(0, 1 - c * c));
    return unit(n * c + x * (s * cosf(angle)) + y * (s * sinf(angle)));
}

struct Hit {
    unsigned primitive;
    float distance;
};
static __forceinline__ __device__ Hit intersect(float3 origin, float3 direction, float limit) {
    unsigned primitive = ~0u, distance = 0;
    optixTrace(params.scene, origin, direction, 0.f, limit, 0.f, 255, OPTIX_RAY_FLAG_DISABLE_ANYHIT,
               0, 1, 0, primitive, distance);
    return {primitive, __uint_as_float(distance)};
}
static __forceinline__ __device__ bool visible(float3 origin, float3 direction, float limit) {
    unsigned occluded = 0, unused = 0;
    optixTrace(params.scene, origin, direction, 0.f, limit, 0.f, 255,
               OPTIX_RAY_FLAG_DISABLE_ANYHIT | OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT, 0, 1, 0,
               occluded, unused);
    return occluded == 0;
}
extern "C" __global__ void __closesthit__surface() {
    optixSetPayload_0(optixGetPrimitiveIndex() + 1);
    optixSetPayload_1(__float_as_uint(optixGetRayTmax()));
}
extern "C" __global__ void __miss__empty() {}

struct Bsdf {
    float3 value;
    float pdf;
};
static __forceinline__ __device__ float ggxD(float nh, float a2) {
    const float d = nh * nh * (a2 - 1) + 1;
    return a2 / (pi * d * d);
}
static __forceinline__ __device__ float smith(float nv, float a2) {
    return 2 * nv / (nv + sqrtf(a2 + (1 - a2) * nv * nv));
}
static __forceinline__ __device__ Bsdf evaluate(Material m, float3 n, float3 v, float3 l) {
    const float nl = dot(n, l), nv = dot(n, v);
    if (nl <= 0 || nv <= 0)
        return {splat(0), 0};
    if (m.kind == Diffuse)
        return {m.color * (1 / pi), nl / pi};
    const float3 h = unit(v + l);
    const float nh = fmaxf(0, dot(n, h)), vh = fmaxf(1e-6f, dot(v, h));
    const float alpha = fmaxf(0.025f, m.roughness * m.roughness);
    const float a2 = alpha * alpha, d = ggxD(nh, a2);
    const float3 fresnel = m.color + (splat(1) - m.color) * powf(1 - vh, 5);
    return {fresnel * (d * smith(nv, a2) * smith(nl, a2) / (4 * nv * nl)), d * nh / (4 * vh)};
}
static __forceinline__ __device__ float powerWeight(float a, float b) {
    return a * a / (a * a + b * b);
}
static __forceinline__ __device__ float3 offset(float3 p, float3 g, float3 d) {
    return p + g * (dot(g, d) > 0 ? epsilon : -epsilon);
}
static __forceinline__ __device__ float3 tracePath(float3 origin, float3 ray, unsigned &rng) {
    float3 radiance = splat(0), weight = splat(1);
    float previousPdf = 0, rouletteScale = 1;
    float3 previousPoint = origin;
    for (unsigned depth = 0; depth <= params.bounces; ++depth) {
        const Hit hit = intersect(origin, ray, 1e16f);
        if (hit.primitive == ~0u)
            break;
        const TriangleData triangle = params.triangles[hit.primitive - 1];
        const Material m = params.materials[triangle.material];
        const float3 p = origin + ray * hit.distance;
        if (m.kind == Emitter) {
            const float cosine = -dot(params.light.normal, ray);
            if (cosine > 0) {
                const float3 displacement = p - previousPoint;
                const float lightPdf =
                    dot(displacement, displacement) / (cosine * params.light.area);
                const float mis = previousPdf > 0 ? powerWeight(previousPdf, lightPdf) : 1;
                radiance = radiance + weight * m.color * mis;
            }
            break;
        }
        if (depth == params.bounces)
            break;

        const bool front = dot(triangle.normal, ray) < 0;
        const float3 g = triangle.normal * (front ? 1.f : -1.f);
        float3 n = triangle.smooth ? unit(p - triangle.center) * (front ? 1.f : -1.f) : g;
        if (dot(n, ray) >= -1e-5f)
            n = g;
        const float3 view = ray * (-1);
        previousPoint = p;

        if (m.kind == Glass) {
            const float eta = front ? 1 / m.ior : m.ior;
            const float ci = fminf(1.f, dot(view, n));
            const float sin2 = eta * eta * fmaxf(0, 1 - ci * ci);
            const float ct = sqrtf(fmaxf(0, 1 - sin2));
            const float rs = (eta * ci - ct) / (eta * ci + ct);
            const float rp = (ci - eta * ct) / (ci + eta * ct);
            if (sin2 >= 1 || random(rng) < 0.5f * (rs * rs + rp * rp)) {
                ray = reflect(ray, n);
                if (dot(ray, g) <= 0)
                    break;
            } else {
                ray = unit(ray * eta + n * (eta * ci - ct));
                if (dot(ray, g) >= 0)
                    break;
                weight = weight * m.color * (eta * eta);
                rouletteScale /= eta * eta;
            }
            previousPdf = 0;
        } else {
            const AreaLight light = params.light;
            const float3 lp = light.corner + light.edgeU * random(rng) + light.edgeV * random(rng);
            const float3 delta = lp - p;
            const float distance2 = dot(delta, delta);
            const float3 l = delta * rsqrtf(distance2);
            const float lightCosine = -dot(light.normal, l), nl = dot(n, l);
            if (nl > 0 && lightCosine > 0 && dot(g, l) > 0) {
                const float pdf = distance2 / (light.area * lightCosine);
                const Bsdf bsdf = evaluate(m, n, view, l);
                const float3 shadowOrigin = offset(p, g, l);
                const float3 shadowDelta = lp - shadowOrigin;
                const float shadowDistance = sqrtf(dot(shadowDelta, shadowDelta));
                if (visible(shadowOrigin, shadowDelta * (1 / shadowDistance),
                            shadowDistance - epsilon)) {
                    radiance = radiance + weight * bsdf.value * light.emission *
                                              (nl * powerWeight(pdf, bsdf.pdf) / pdf);
                }
            }

            if (m.kind == Diffuse) {
                ray = around(n, sqrtf(1 - random(rng)), rng);
            } else {
                const float alpha = fmaxf(0.025f, m.roughness * m.roughness), u = random(rng);
                const float3 h = around(n, sqrtf((1 - u) / (1 + (alpha * alpha - 1) * u)), rng);
                if (dot(view, h) <= 0)
                    break;
                ray = reflect(ray, h);
            }
            if (dot(g, ray) <= 0)
                break;
            const Bsdf bsdf = evaluate(m, n, view, ray);
            if (bsdf.pdf <= 0)
                break;
            weight = weight * bsdf.value * (dot(n, ray) / bsdf.pdf);
            previousPdf = bsdf.pdf;
        }

        origin = offset(p, g, ray);
        if (depth >= 3) {
            const float probability =
                fminf(0.95f, fmaxf(0.05f, maxChannel(weight) * rouletteScale));
            if (random(rng) >= probability)
                break;
            weight = weight * (1 / probability);
        }
    }
    return radiance;
}

static __forceinline__ __device__ unsigned displayChannel(float x) {
    x = fmaxf(0, x * exp2f(params.exposure));
    x = fminf(1, (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f));
    x = x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - 0.055f;
    return unsigned(255 * x + 0.5f);
}
extern "C" __global__ void __raygen__frame() {
    const uint3 index = optixGetLaunchIndex();
    const unsigned i = index.y * params.width + index.x;
    if (params.pass == 1) {
        const float4 color = params.display[i];
        params.pixels[i] = 0xff000000u | (displayChannel(color.x) << 16) |
                           (displayChannel(color.y) << 8) | displayChannel(color.z);
        return;
    }
    unsigned rng = hash(i ^ hash(params.sample + 0x9e3779b9u));
    const Camera c = params.camera;
    const float x = (2 * (index.x + random(rng)) / params.width - 1) * c.halfHeight *
                    (float(params.width) / params.height);
    const float y = (1 - 2 * (index.y + random(rng)) / params.height) * c.halfHeight;
    const float3 direction = c.forward + c.right * x + c.up * y;
    float3 lens = c.eye;
    if (c.aperture > 0) {
        const float radius = c.aperture * sqrtf(random(rng)), phi = 2 * pi * random(rng);
        lens = lens + c.right * (radius * cosf(phi)) + c.up * (radius * sinf(phi));
    }
    const float3 color = tracePath(lens, unit(c.eye + direction * c.focus - lens), rng);
    const float4 previous = params.sample ? params.film[i] : make_float4(0, 0, 0, 0);
    const float t = 1.f / (params.sample + 1);
    params.film[i] = make_float4(previous.x + (color.x - previous.x) * t,
                                 previous.y + (color.y - previous.y) * t,
                                 previous.z + (color.z - previous.z) * t, 1);
}
