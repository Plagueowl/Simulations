#version 330 compatibility
uniform vec2 resolution;
uniform vec4 camera;
uniform vec4 probes[16];
uniform int count;
out vec4 pixel;
const float PI = 3.14159265;
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + 1.), f.x), f.y);
}
float cloud(vec2 p) {
    return .53 * noise(p) + .28 * noise(p * 2.1) + .13 * noise(p * 4.4) + .06 * noise(p * 9.);
}
vec3 sky(vec3 d, bool farSide) {
    float angle = camera.w * .008;
    d.xz = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * d.xz;
    vec2 uv = vec2(atan(d.z, d.x) / (2. * PI) + .5, asin(clamp(d.y, -1., 1.)) / PI + .5);
    vec2 q = vec2(d.x + .45 * d.z, d.y - .37 * d.z);
    float density = cloud(q * 5. + (farSide ? 16. : 2.));
    float belt = exp(-5. * abs(q.y + .25 * sin(q.x * 3.) + .5 * (density - .5)));
    vec3 col = mix(vec3(.002, .004, .013), farSide ? vec3(.84, .20, .046) : vec3(.08, .32, .54),
                   belt * pow(density, 2.4));
    col += belt * pow(density, 5.) * (farSide ? vec3(1.6, .77, .25) : vec3(.42, .76, 1.2));
    for (int j = 0; j < 2; j++) {
        vec2 cell = uv * vec2(650., 325.) * (1. + float(j));
        vec2 center = .15 + .7 * vec2(hash(floor(cell) + 3.), hash(floor(cell) + 11.));
        vec2 delta = fract(cell) - center;
        col += step(.958, hash(floor(cell))) * exp(-dot(delta, delta) * 27.) * vec3(.84, .92, 1.);
    }
    return col;
}
vec3 paintProbe(vec3 normal, float id) {
    vec3 tint = mix(vec3(.12, .82, .85), vec3(1., .42, .10), mod(id, 2.));
    float bands = smoothstep(.38, .50, abs(sin(normal.y * 8.)));
    return mix(vec3(1.15), tint, bands) *
           (.28 + .95 * max(0., dot(normal, normalize(vec3(-.4, .7, .5)))));
}
void main() {
    vec2 uv = (2. * gl_FragCoord.xy - resolution) / resolution.y;
    vec3 axis = vec3(cos(camera.y) * sin(camera.x), sin(camera.y), cos(camera.y) * cos(camera.x));
    vec3 right = normalize(cross(-axis, vec3(0, 1, 0))), up = cross(right, -axis);
    vec3 lateral = right * uv.x + up * uv.y;
    vec3 tangent = length(lateral) > 0. ? normalize(lateral) : right;
    float l = camera.z, r = sqrt(1. + l * l), alpha = atan(.40 * length(lateral));
    float u = -sign(l) * cos(alpha), b = r * sin(alpha), phi = 0.;
    vec3 pos = r * axis, radial = axis;
    for (int i = 0; i < 410; i++) {
        float h = clamp(.09 * abs(l), .045, .72), den = 1. + l * l;
        float halfU = u + .5 * h * b * b * l / (den * den);
        float midL = l + .5 * h * halfU;
        float nextL = l + h * halfU, nextDen = 1. + nextL * nextL;
        phi += h * b / (1. + midL * midL);
        u = halfU + .5 * h * b * b * nextL / (nextDen * nextDen);
        radial = cos(phi) * axis + sin(phi) * tangent;
        vec3 nextPos = sqrt(nextDen) * radial;
        for (int j = 0; j < count; j++) {
            vec4 obj = probes[j];
            if (obj.x * l < 0. && obj.x * nextL < 0.)
                continue;
            vec3 center = sqrt(1. + obj.x * obj.x) * vec3(sin(obj.y), 0, cos(obj.y));
            vec3 seg = nextPos - pos, oc = pos - center;
            float len2 = max(dot(seg, seg), 1e-12), proj = dot(seg, oc),
                  disc = proj * proj - len2 * (dot(oc, oc) - obj.z * obj.z);
            if (disc >= 0.) {
                float t = (-proj - sqrt(disc)) / len2;
                if (t >= 0. && t <= 1. && obj.x * mix(l, nextL, t) >= 0.) {
                    vec3 color = paintProbe(normalize(oc + t * seg), obj.w);
                    pixel = vec4(pow(1. - exp(-color), vec3(.455)), 1);
                    return;
                }
            }
        }
        l = nextL;
        pos = nextPos;
        if (abs(l) > 16. && l * u > 0.)
            break;
    }

    float farPhi = phi + b / max(abs(l), 1.);
    vec3 dir = cos(farPhi) * axis + sin(farPhi) * tangent;
    vec3 col = sky(dir, l < 0.);
    pixel = vec4(pow(1. - exp(-col), vec3(.455)), 1);
}