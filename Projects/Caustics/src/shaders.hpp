#pragma once

namespace shaders {
inline constexpr char photonVertex[] = R"GLSL(#version 330 core

uniform vec3 uLight;
uniform float uPower;
uniform bool uDispersion;
uniform vec3 uA[32], uB[32];

const float FAR = 1e5;
const float EPS = .003;
const float ORB = .17;
const float MAP_EXTENT = 8.;
const vec3 GLASS_BALL = vec3(0., 1.09, .4);
const vec3 PRISM = vec3(-2.55, 0., -.14);
const vec3 CAGE = vec3(2.62, 1.17, -.35);
const vec3 WARM = vec3(1., .86, .70);

struct Hit {
    float t;
    vec3 n;
    int id;
};
void take(inout Hit h, float t, vec3 n, int id) {
    if (t > EPS && t < h.t)
        h = Hit(t, n, id);
}
bool bound(vec3 p, vec3 d, float r) {
    float b = dot(p, d);
    return dot(p, p) <= r * r || (b < 0. && b * b - dot(p, p) + r * r >= 0.);
}
void sphere(inout Hit h, vec3 p, vec3 d, float r, int id) {
    float b = dot(p, d), disc = b * b - dot(p, p) + r * r;
    if (disc < 0.)
        return;
    float t = -b - sqrt(disc);
    if (t <= EPS)
        t = -b + sqrt(disc);
    take(h, t, (p + t * d) / r, id);
}
void capSphere(inout Hit h, vec3 p, vec3 d, vec3 axis, float signDir, int id) {
    const float r = .102;
    float b = dot(p, d), disc = b * b - dot(p, p) + r * r;
    if (disc < 0.)
        return;
    float root = sqrt(disc);
    for (int i = 0; i < 2; i++) {
        float t = -b + (i == 0 ? -root : root);
        vec3 n = p + t * d;
        if (dot(n, axis) * signDir >= 0.)
            take(h, t, n / r, id);
    }
}
void strut(inout Hit h, vec3 p, vec3 d, vec3 a, vec3 b, int id) {
    const float r = .102;
    vec3 edge = b - a;
    vec3 axis = normalize(edge), rel = p - a;
    float height = length(edge), y = dot(rel, axis), dy = dot(d, axis);
    vec3 radial = rel - y * axis, delta = d - dy * axis;
    float qa = dot(delta, delta), qb = dot(radial, delta);
    float disc = qb * qb - qa * (dot(radial, radial) - r * r);
    if (disc >= 0. && qa > 1e-7) {
        float root = sqrt(disc);
        for (int i = 0; i < 2; i++) {
            float t = (-qb + (i == 0 ? -root : root)) / qa;
            if (y + t * dy >= 0. && y + t * dy <= height)
                take(h, t, (radial + t * delta) / r, id);
        }
    }
    capSphere(h, rel, d, axis, -1., id);
    capSphere(h, p - b, d, axis, 1., id);
}
void planeClip(vec3 p, vec3 d, vec3 n, float limit, inout float enter, inout float leave,
               inout vec3 front, inout vec3 back) {
    float q = limit - dot(n, p), v = dot(n, d);
    if (abs(v) < 1e-6) {
        if (q < 0.)
            enter = FAR;
        return;
    }
    float t = q / v;
    if (v < 0. && t > enter) {
        enter = t;
        front = n;
    }
    if (v > 0. && t < leave) {
        leave = t;
        back = n;
    }
}
void prism(inout Hit h, vec3 p, vec3 d) {
    float a = -FAR, b = FAR;
    vec3 front = vec3(0), back = vec3(0);
    planeClip(p, d, vec3(0, -1, 0), -.02, a, b, front, back);
    planeClip(p, d, vec3(0, 0, 1), .72, a, b, front, back);
    planeClip(p, d, vec3(0, 0, -1), .72, a, b, front, back);
    planeClip(p, d, normalize(vec3(1.88, .96, 0)), .87, a, b, front, back);
    planeClip(p, d, normalize(vec3(-1.88, .96, 0)), .87, a, b, front, back);
    if (a < b) {
        if (a > EPS)
            take(h, a, front, 1);
        else
            take(h, b, back, 1);
    }
}
void box(inout Hit h, vec3 p, vec3 d, vec3 r, int id) {
    float a = -FAR, b = FAR;
    vec3 front = vec3(0), back = vec3(0);
    for (int i = 0; i < 3; i++) {
        vec3 axis = vec3(0);
        axis[i] = 1.;
        planeClip(p, d, axis, r[i], a, b, front, back);
        planeClip(p, d, -axis, r[i], a, b, front, back);
    }
    if (a < b) {
        if (a > EPS)
            take(h, a, front, id);
        else
            take(h, b, back, id);
    }
}
Hit scene(vec3 p, vec3 d, int medium, bool orb) {
    Hit h = Hit(FAR, vec3(0), -1);
    if (medium == 1) {
        prism(h, p - PRISM, d);
        return h;
    }
    if (medium == 2) {
        sphere(h, p - GLASS_BALL, d, 1.05, 2);
        return h;
    }
    if (medium >= 10) {
        strut(h, p, d, uA[medium - 10], uB[medium - 10], medium);
        return h;
    }
    if (d.y < -.0001)
        take(h, -p.y / d.y, vec3(0, 1, 0), 0);
    if (bound(p - (PRISM + vec3(0, .93, 0)), d, 1.58))
        prism(h, p - PRISM, d);
    sphere(h, p - GLASS_BALL, d, 1.05, 2);
    if (bound(p - CAGE, d, 1.8)) {
        for (int i = 0; i < 32; i++)
            strut(h, p, d, uA[i], uB[i], 10 + i);
    }
    sphere(h, p - vec3(-3.82, .48, 1.46), d, .48, 3);
    sphere(h, p - vec3(4.07, .35, 1.36), d, .35, 4);
    box(h, p - vec3(1.12, .48, -2.08), d, vec3(.44, .48, .45), 5);
    box(h, p - vec3(-1.13, .35, -1.65), d, vec3(.32, .35, .30), 6);
    if (orb)
        sphere(h, p - uLight, d, ORB, 7);
    return h;
}
bool glass(int id) {
    return id == 1 || id == 2 || id >= 10;
}
float ior(int id, int band) {
    float base = id == 1 ? 1.57 : (id == 2 ? 1.50 : 1.48);
    return base + (uDispersion ? float(band - 1) * (id == 1 ? .027 : .012) : 0.);
}
float fresnel(float c, float n) {
    float r = (1. - n) / (1. + n);
    return r * r + (1. - r * r) * pow(1. - clamp(c, 0., 1.), 5.);
}
float channel(vec3 color, int band) {
    return color[band];
}

out vec3 vFlux;
float hash(uint x) {
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return float(x >> 8u) / 16777216.;
}
void main() {
    gl_Position = vec4(-2., -2., 0., 1.);
    gl_PointSize = 5.;
    vFlux = vec3(0.);
    uint seed = uint((gl_VertexID / 9) * 3 + gl_VertexID % 3) * 13u;
    int group = gl_VertexID % 3, band = (gl_VertexID / 3) % 3;
    vec3 center = group == 0 ? PRISM + vec3(0, .93, 0) : (group == 1 ? GLASS_BALL : CAGE);
    float radius = group == 0 ? 1.58 : (group == 1 ? 1.05 : 1.78);
    vec3 p = uLight;
    float oy = 2. * hash(seed + 1u) - 1., phi = 6.283185 * hash(seed + 2u);
    p += ORB * vec3(sqrt(1. - oy * oy) * cos(phi), oy, sqrt(1. - oy * oy) * sin(phi));
    vec3 toward = center - p;
    float dist = length(toward);
    vec3 axis = toward / max(dist, .0001);
    if (dist < .0001)
        axis = vec3(0, 1, 0);
    vec3 right = normalize(cross(axis, abs(axis.y) > .95 ? vec3(1, 0, 0) : vec3(0, 1, 0)));
    float minCos = dist <= radius ? -1. : sqrt(1. - pow(radius / dist, 2.));
    float c = mix(minCos, 1., hash(seed + 3u)), az = 6.283185 * hash(seed + 4u);
    vec3 d = axis * c + sqrt(1. - c * c) * (right * cos(az) + cross(axis, right) * sin(az));
    float weight = (1. - minCos) * channel(WARM, band);
    int medium = 0;
    for (int bounce = 0; bounce < 9; bounce++) {
        Hit h = scene(p, d, medium, false);
        p += d * h.t;
        if (h.id == 0 && bounce >= 1) {
            vec2 uv = p.xz / MAP_EXTENT;
            gl_Position = vec4(uv, 0., 1.);

            vFlux[band] = min(.080, weight * .33);
            return;
        }
        if (!glass(h.id))
            return;
        if (bounce == 0 && (group == 0 ? h.id != 1 : (group == 1 ? h.id != 2 : h.id < 10)))
            return;
        bool entering = medium == 0 && dot(d, h.n) < 0.;
        vec3 n = entering ? h.n : -h.n;
        float index = ior(h.id, band);
        vec3 t = refract(d, n, entering ? 1. / index : index);
        if (dot(t, t) < .0001)
            d = reflect(d, n);
        else {
            weight *= 1. - fresnel(dot(-d, n), index);
            d = t;
            medium = entering ? h.id : 0;
        }
        p += d * EPS;
    }
}
)GLSL";
inline constexpr char photonFragment[] = R"GLSL(#version 330 core
in vec3 vFlux;
out vec4 pixel;
void main() {
    vec2 p = gl_PointCoord * 2. - 1.;
    float w = max(0., 1. - dot(p, p));
    pixel = vec4(vFlux * w, 1.);
}
)GLSL";
inline constexpr char screenVertex[] = R"GLSL(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2. - 1., 0., 1.);
}
)GLSL";
inline constexpr char screenFragment[] = R"GLSL(#version 330 core

uniform vec3 uLight;
uniform float uPower;
uniform bool uDispersion;
uniform vec3 uA[32], uB[32];

const float FAR = 1e5;
const float EPS = .003;
const float ORB = .17;
const float MAP_EXTENT = 8.;
const vec3 GLASS_BALL = vec3(0., 1.09, .4);
const vec3 PRISM = vec3(-2.55, 0., -.14);
const vec3 CAGE = vec3(2.62, 1.17, -.35);
const vec3 WARM = vec3(1., .86, .70);

struct Hit {
    float t;
    vec3 n;
    int id;
};
void take(inout Hit h, float t, vec3 n, int id) {
    if (t > EPS && t < h.t)
        h = Hit(t, n, id);
}
bool bound(vec3 p, vec3 d, float r) {
    float b = dot(p, d);
    return dot(p, p) <= r * r || (b < 0. && b * b - dot(p, p) + r * r >= 0.);
}
void sphere(inout Hit h, vec3 p, vec3 d, float r, int id) {
    float b = dot(p, d), disc = b * b - dot(p, p) + r * r;
    if (disc < 0.)
        return;
    float t = -b - sqrt(disc);
    if (t <= EPS)
        t = -b + sqrt(disc);
    take(h, t, (p + t * d) / r, id);
}
void capSphere(inout Hit h, vec3 p, vec3 d, vec3 axis, float signDir, int id) {
    const float r = .102;
    float b = dot(p, d), disc = b * b - dot(p, p) + r * r;
    if (disc < 0.)
        return;
    float root = sqrt(disc);
    for (int i = 0; i < 2; i++) {
        float t = -b + (i == 0 ? -root : root);
        vec3 n = p + t * d;
        if (dot(n, axis) * signDir >= 0.)
            take(h, t, n / r, id);
    }
}
void strut(inout Hit h, vec3 p, vec3 d, vec3 a, vec3 b, int id) {
    const float r = .102;
    vec3 edge = b - a;
    vec3 axis = normalize(edge), rel = p - a;
    float height = length(edge), y = dot(rel, axis), dy = dot(d, axis);
    vec3 radial = rel - y * axis, delta = d - dy * axis;
    float qa = dot(delta, delta), qb = dot(radial, delta);
    float disc = qb * qb - qa * (dot(radial, radial) - r * r);
    if (disc >= 0. && qa > 1e-7) {
        float root = sqrt(disc);
        for (int i = 0; i < 2; i++) {
            float t = (-qb + (i == 0 ? -root : root)) / qa;
            if (y + t * dy >= 0. && y + t * dy <= height)
                take(h, t, (radial + t * delta) / r, id);
        }
    }
    capSphere(h, rel, d, axis, -1., id);
    capSphere(h, p - b, d, axis, 1., id);
}
void planeClip(vec3 p, vec3 d, vec3 n, float limit, inout float enter, inout float leave,
               inout vec3 front, inout vec3 back) {
    float q = limit - dot(n, p), v = dot(n, d);
    if (abs(v) < 1e-6) {
        if (q < 0.)
            enter = FAR;
        return;
    }
    float t = q / v;
    if (v < 0. && t > enter) {
        enter = t;
        front = n;
    }
    if (v > 0. && t < leave) {
        leave = t;
        back = n;
    }
}
void prism(inout Hit h, vec3 p, vec3 d) {
    float a = -FAR, b = FAR;
    vec3 front = vec3(0), back = vec3(0);
    planeClip(p, d, vec3(0, -1, 0), -.02, a, b, front, back);
    planeClip(p, d, vec3(0, 0, 1), .72, a, b, front, back);
    planeClip(p, d, vec3(0, 0, -1), .72, a, b, front, back);
    planeClip(p, d, normalize(vec3(1.88, .96, 0)), .87, a, b, front, back);
    planeClip(p, d, normalize(vec3(-1.88, .96, 0)), .87, a, b, front, back);
    if (a < b) {
        if (a > EPS)
            take(h, a, front, 1);
        else
            take(h, b, back, 1);
    }
}
void box(inout Hit h, vec3 p, vec3 d, vec3 r, int id) {
    float a = -FAR, b = FAR;
    vec3 front = vec3(0), back = vec3(0);
    for (int i = 0; i < 3; i++) {
        vec3 axis = vec3(0);
        axis[i] = 1.;
        planeClip(p, d, axis, r[i], a, b, front, back);
        planeClip(p, d, -axis, r[i], a, b, front, back);
    }
    if (a < b) {
        if (a > EPS)
            take(h, a, front, id);
        else
            take(h, b, back, id);
    }
}
Hit scene(vec3 p, vec3 d, int medium, bool orb) {
    Hit h = Hit(FAR, vec3(0), -1);
    if (medium == 1) {
        prism(h, p - PRISM, d);
        return h;
    }
    if (medium == 2) {
        sphere(h, p - GLASS_BALL, d, 1.05, 2);
        return h;
    }
    if (medium >= 10) {
        strut(h, p, d, uA[medium - 10], uB[medium - 10], medium);
        return h;
    }
    if (d.y < -.0001)
        take(h, -p.y / d.y, vec3(0, 1, 0), 0);
    if (bound(p - (PRISM + vec3(0, .93, 0)), d, 1.58))
        prism(h, p - PRISM, d);
    sphere(h, p - GLASS_BALL, d, 1.05, 2);
    if (bound(p - CAGE, d, 1.8)) {
        for (int i = 0; i < 32; i++)
            strut(h, p, d, uA[i], uB[i], 10 + i);
    }
    sphere(h, p - vec3(-3.82, .48, 1.46), d, .48, 3);
    sphere(h, p - vec3(4.07, .35, 1.36), d, .35, 4);
    box(h, p - vec3(1.12, .48, -2.08), d, vec3(.44, .48, .45), 5);
    box(h, p - vec3(-1.13, .35, -1.65), d, vec3(.32, .35, .30), 6);
    if (orb)
        sphere(h, p - uLight, d, ORB, 7);
    return h;
}
bool glass(int id) {
    return id == 1 || id == 2 || id >= 10;
}
float ior(int id, int band) {
    float base = id == 1 ? 1.57 : (id == 2 ? 1.50 : 1.48);
    return base + (uDispersion ? float(band - 1) * (id == 1 ? .027 : .012) : 0.);
}
float fresnel(float c, float n) {
    float r = (1. - n) / (1. + n);
    return r * r + (1. - r * r) * pow(1. - clamp(c, 0., 1.), 5.);
}
float channel(vec3 color, int band) {
    return color[band];
}

uniform sampler2D uPhotons;
uniform bool uCaustics;
uniform vec2 uSize;
uniform vec3 uEye, uForward, uRight, uUp;
out vec4 pixel;

vec3 sky(vec3 d) {
    float gradient = smoothstep(-.13, .72, d.y);
    vec3 c = mix(vec3(.11, .16, .19), vec3(.23, .31, .36), gradient);
    float panel = pow(max(dot(d, normalize(vec3(-.7, .85, .35))), 0.), 27.);
    return c + vec3(.54, .64, .68) * panel;
}
vec3 albedo(int id, vec3 p) {
    if (id == 3)
        return vec3(.67, .055, .095);
    if (id == 4)
        return vec3(.86, .48, .05);
    if (id == 5)
        return vec3(.035, .52, .44);
    if (id == 6)
        return vec3(.24, .085, .68);
    vec2 f = abs(fract(p.xz + .5) - .5);
    float line = 1. - smoothstep(.008, .022 + length(p - uEye) * .001, max(0., min(f.x, f.y)));
    return mix(vec3(.22, .27, .28), vec3(.31, .37, .38),
               line * .46 * (1. - smoothstep(15., 45., length(p - uEye))));
}
vec3 surface(Hit h, vec3 p, vec3 d) {
    if (h.id < 0)
        return sky(d);
    if (h.id == 7)
        return WARM * (.57 + .8 * uPower) * (.68 + .32 * abs(dot(h.n, d)));
    vec3 base = albedo(h.id, p);
    vec3 to = uLight - p;
    float dist = length(to);
    vec3 l = to / max(dist, .0001);
    float cosine = max(dot(h.n, l), 0.);
    float vis = 0.;
    if (cosine > 0.) {
        vec3 tangent = normalize(cross(l, abs(l.y) > .95 ? vec3(1, 0, 0) : vec3(0, 1, 0)));
        for (int i = -1; i <= 1; i++) {
            vec3 ray = normalize(to + tangent * float(i) * ORB * .74);
            Hit obstacle = scene(p + h.n * EPS * 2., ray, 0, false);
            vis += (obstacle.t >= dist - ORB ? 1. : (glass(obstacle.id) ? .22 : 0.)) / 3.;
        }
    }
    vec3 result =
        base * (vec3(.27, .32, .38) + WARM * cosine * vis * uPower * 5. / (1. + dist * dist));
    vec3 halfway = normalize(l - d);
    result += WARM * pow(max(dot(halfway, h.n), 0.), 45.) * vis * uPower / (.9 + dist * dist);
    if (h.id == 0 && uCaustics && max(abs(p.x), abs(p.z)) < MAP_EXTENT) {
        vec2 uv = .5 + p.xz / (2. * MAP_EXTENT);
        float fade = 1. - smoothstep(.92, 1., max(abs(p.x), abs(p.z)) / MAP_EXTENT);
        result += texture(uPhotons, uv).rgb * base * uPower * 8. * fade;
    }
    return result;
}
float trace(vec3 p, vec3 d, Hit h, int band) {
    float sum = 0., throughput = 1.;
    int medium = 0;
    for (int step = 0; step < 10; step++) {
        if (h.id < 0)
            return sum + throughput * channel(sky(d), band);
        p += d * h.t;
        if (!glass(h.id))
            return sum + throughput * channel(surface(h, p, d), band);
        bool entering = medium == 0 && dot(d, h.n) < 0.;
        vec3 n = entering ? h.n : -h.n;
        float index = ior(h.id, band);
        vec3 t = refract(d, n, entering ? 1. / index : index);
        vec3 r = reflect(d, n);
        if (dot(t, t) < .0001)
            d = r;
        else {
            float f = fresnel(dot(-d, n), index);
            if (entering) {
                vec3 origin = p + r * EPS;
                Hit mirror = scene(origin, r, 0, true);
                vec3 reflected =
                    glass(mirror.id) ? sky(r) : surface(mirror, origin + r * mirror.t, r);
                sum += throughput * f * channel(reflected, band);
            }
            throughput *= 1. - f;
            medium = entering ? h.id : 0;
            d = t;
        }
        p += d * EPS;
        h = scene(p, d, medium, true);
    }
    return sum + throughput * channel(sky(d), band) * .45;
}
void main() {
    vec2 v = (2. * gl_FragCoord.xy - uSize) / uSize.y;
    vec3 d = normalize(uForward + .53 * (uRight * v.x + uUp * v.y));
    Hit h = scene(uEye, d, 0, true);
    vec3 c;
    if (glass(h.id)) {
        c = vec3(trace(uEye, d, h, 0), trace(uEye, d, h, 1), trace(uEye, d, h, 2));
    } else
        c = surface(h, uEye + d * h.t, d);
    c = pow(1. - exp(-c * 1.18), vec3(1. / 2.2));
    pixel = vec4(c, 1.);
}
)GLSL";
}
