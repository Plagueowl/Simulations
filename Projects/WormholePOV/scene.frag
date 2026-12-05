#version 330 compatibility
uniform vec2 resolution;
uniform int qualityLevel;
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
uniform int stationCount;
uniform vec4 stations[12];
uniform vec4 heading;
void part(vec3 o, vec3 d, vec3 offset, vec3 radii, vec3 paint, inout float nearest,
          inout vec3 color) {
    vec3 q = (o - offset) / radii, v = d / radii;
    float a = dot(v, v), b = dot(q, v), c = dot(q, q) - 1.;
    float disc = b * b - a * c;
    if (disc < 0. || a < 1e-12)
        return;
    float t = (-b - sqrt(disc)) / a;
    if (t < 0. || t > 1. || t >= nearest)
        return;
    nearest = t;
    vec3 normal = normalize((o + t * d - offset) / (radii * radii));
    float diffuse = max(0., dot(normal, normalize(vec3(-.4, .85, .65))));
    float gloss =
        pow(max(0., dot(reflect(normalize(d), normal), normalize(vec3(-.4, .85, .65)))), 22.);
    color = paint * (.34 + .95 * diffuse) + .35 * gloss;
}
bool stationHit(vec3 p, vec3 next, float l0, float l1, inout float nearest, out vec3 color) {
    bool found = false;
    vec3 d = next - p;
    float len2 = max(dot(d, d), 1e-12);
    for (int j = 0; j < stationCount; j++) {
        vec4 s = stations[j];
        if (max(l0 * s.w, l1 * s.w) < 0.)
            continue;
        vec3 o = p - s.xyz;
        vec3 near = o + d * clamp(-dot(o, d) / len2, 0., 1.);
        if (dot(near, near) > .95)
            continue;
        float t = nearest;
        vec3 shade = vec3(0);
        vec3 pearl = vec3(.82, .88, .89), navy = vec3(.035, .09, .16), copper = vec3(1., .42, .08),
             glass = vec3(.08, .55, .68);
        if (abs(s.w) < 1.5) {
            part(o, d, vec3(0), vec3(.22, .17, .61), pearl, t, shade);
            part(o, d, vec3(0, .12, .16), vec3(.16, .13, .27), glass, t, shade);
            part(o, d, vec3(0, 0, -.13), vec3(.73, .048, .23), navy, t, shade);
            for (int k = -1; k <= 1; k += 2) {
                float x = .51 * float(k);
                part(o, d, vec3(x, 0, -.15), vec3(.10, .10, .31), pearl, t, shade);
                part(o, d, vec3(x, 0, -.42), vec3(.085, .083, .08), copper, t, shade);
            }
        } else {
            part(o, d, vec3(0, .32, 0), vec3(.18, .18, .17), pearl, t, shade);
            part(o, d, vec3(0, .33, .08), vec3(.157, .123, .112), copper, t, shade);
            part(o, d, vec3(0, .02, 0), vec3(.16, .21, .13), pearl, t, shade);
            part(o, d, vec3(0, .04, -.12), vec3(.145, .16, .09), navy, t, shade);
            for (int k = -1; k <= 1; k += 2) {
                float sgn = float(k);
                part(o, d, vec3(.087 * sgn, -.235, 0), vec3(.072, .16, .085), pearl, t, shade);
                part(o, d, vec3(.087 * sgn, -.375, .025), vec3(.08, .07, .105), navy, t, shade);
                part(o, d, vec3(.204 * sgn, .05 + .11 * sgn, 0), vec3(.061, .158, .07), pearl, t,
                     shade);
            }
        }
        if (t < nearest && mix(l0, l1, t) * s.w >= 0.) {
            nearest = t;
            color = shade;
            found = true;
        }
    }
    return found;
}

float flare(float l) {
    return sign(l) * max(abs(l) - 8., 0.);
}
float radiusSquared(float l) {
    float q = flare(l);
    return 1.96 + q * q;
}
void main() {
    vec2 uv = (2. * gl_FragCoord.xy - resolution) / resolution.y;
    vec3 axis = vec3(cos(camera.y) * sin(camera.x), sin(camera.y), cos(camera.y) * cos(camera.x));
    vec3 f = heading.w > 0. ? heading.xyz : -axis;
    vec3 right = normalize(cross(f, vec3(0, 1, 0))), up = cross(right, f);
    vec3 dir0 = normalize(f + .40 * ((camera.z < 0. ? -right : right) * uv.x + up * uv.y));
    float l = camera.z, r = sqrt(radiusSquared(l)),
          radialVelocity = clamp(dot(dir0, axis), -1., 1.);
    vec3 lateral = dir0 - axis * radialVelocity;
    vec3 tangent = length(lateral) > 1e-6 ? normalize(lateral) : right;
    float u = (l < 0. ? -1. : 1.) * radialVelocity, b = r * length(lateral), phi = 0.;
    vec3 pos = r * axis, radial = axis;
    for (int i = 0; i < (qualityLevel == 2 ? 2400 : qualityLevel == 0 ? 760 : 1200); i++) {
        float h = (qualityLevel == 2   ? .5
                   : qualityLevel == 0 ? 1.6
                                       : 1.) *
                  clamp(.09 * abs(flare(l)), .12, .72),
              den = radiusSquared(l);
        float halfU = u + .5 * h * b * b * flare(l) / (den * den);
        float midL = l + .5 * h * halfU;
        float nextL = l + h * halfU, nextDen = radiusSquared(nextL);
        phi += h * b / (radiusSquared(midL));
        u = halfU + .5 * h * b * b * flare(nextL) / (nextDen * nextDen);
        radial = cos(phi) * axis + sin(phi) * tangent;
        vec3 nextPos = sqrt(nextDen) * radial;
        float nearest = 1.01;
        vec3 nearestColor = vec3(0);
        bool contact = stationHit(pos, nextPos, l, nextL, nearest, nearestColor);
        for (int j = 0; j < count; j++) {
            vec4 obj = probes[j];
            if (abs(obj.x) <= 8. &&
                (obj.x < min(l, nextL) - obj.z || obj.x > max(l, nextL) + obj.z))
                continue;
            if (obj.x * l < 0. && obj.x * nextL < 0.)
                continue;
            vec3 center = sqrt(radiusSquared(obj.x)) * vec3(sin(obj.y), 0, cos(obj.y));
            vec3 seg = nextPos - pos, oc = pos - center;
            float len2 = max(dot(seg, seg), 1e-12), proj = dot(seg, oc),
                  disc = proj * proj - len2 * (dot(oc, oc) - obj.z * obj.z);
            if (disc >= 0.) {
                float t = (-proj - sqrt(disc)) / len2;
                if (t >= 0. && t <= 1. && t < nearest && obj.x * mix(l, nextL, t) >= 0.) {
                    vec3 color = paintProbe(normalize(oc + t * seg), obj.w);
                    nearestColor = color;
                    nearest = t;
                    contact = true;
                }
            }
        }
        if (contact) {
            pixel = vec4(pow(1. - exp(-nearestColor), vec3(.455)), 1);
            return;
        }
        l = nextL;
        pos = nextPos;
        if (abs(flare(l)) > 16. && l * u > 0.)
            break;
    }

    float farPhi = phi + b / max(abs(flare(l)), 1.);
    vec3 dir = cos(farPhi) * axis + sin(farPhi) * tangent;
    vec3 col = sky(dir, l < 0.);
    pixel = vec4(pow(1. - exp(-col), vec3(.455)), 1);
}