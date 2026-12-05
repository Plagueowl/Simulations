#version 330 compatibility
uniform vec2 resolution;
uniform int qualityLevel;
uniform vec4 camera;
uniform int gridOn;
uniform int lensOn;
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
vec3 sky(vec3 d) {
    float angle = camera.w * .008;
    d.xz = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * d.xz;
    vec2 uv = vec2(atan(d.z, d.x) / (2. * PI) + .5, asin(clamp(d.y, -1., 1.)) / PI + .5);
    float dust = noise(uv * 28.) * .7 + noise(uv * 76.) * .3;
    float lane = exp(-12. * abs(d.y + .25 * d.x - .13 * d.z));
    vec3 col = vec3(.002, .004, .011) + lane * dust * vec3(.035, .021, .052);
    for (int j = 0; j < 2; j++) {
        vec2 cell = uv * vec2(680., 340.) * (1. + float(j) * 1.7);
        float h = hash(floor(cell));
        vec2 sub = fract(cell) -
                   vec2(.25 + .5 * hash(floor(cell) + 17.), .25 + .5 * hash(floor(cell) + 32.));
        col += step(.952, h) * exp(-dot(sub, sub) * 24.) * (.2 + 1.8 * pow(h, 45.)) *
               mix(vec3(.6, .78, 1.), vec3(1., .81, .61), hash(floor(cell) + 6.));
    }
    return col;
}
float planetSize(int i);
float sheetHeight(vec2 p, vec3 planets[3]) {
    float h = -.45 - 5.1 * inversesqrt(dot(p, p) + .9);
    for (int i = 0; i < 3; i++) {
        vec2 d = p - planets[i].xz;

        h -= 2.5 * planetSize(i) * inversesqrt(dot(d, d) + .24);
    }
    return h;
}
vec3 drawSheet(vec3 origin, vec3 direction, vec3 planets[3]) {
    vec3 bg = vec3(.006, .014, .024);
    float previous = origin.y - sheetHeight(origin.xz, planets);
    for (int j = 1; j <= 224; j++) {
        float t = float(j) * .22;
        vec3 p = origin + t * direction;
        float current = p.y - sheetHeight(p.xz, planets);
        if (current * previous <= 0.) {
            float lo = t - .22, hi = t;
            for (int step = 0; step < 7; step++) {
                float mid = (lo + hi) * .5;
                vec3 q = origin + mid * direction;
                if ((q.y - sheetHeight(q.xz, planets)) * previous > 0.)
                    lo = mid;
                else
                    hi = mid;
            }
            p = origin + .5 * (lo + hi) * direction;
            vec2 offset = abs(fract(p.xz / .55 + .5) - .5) * .55;
            float fade = 1. - smoothstep(11., 15., length(p.xz));
            float width = max(.011, .52 * t / resolution.y);
            float wire = 1. - smoothstep(width * .35, width * 1.65, min(offset.x, offset.y));
            return bg + fade * (vec3(.009, .028, .042) + wire * vec3(.16, .73, .90));
        }
        previous = current;
    }
    return bg;
}
float orbitRadius(int i) {
    return 6.65 + 1.55 * float(i);
}
float planetSize(int i) {
    return i == 0 ? .32 : (i == 1 ? .5 : .39);
}
float orbitAngle(int i) {
    float r = orbitRadius(i);
    return (i == 0 ? .85 : (i == 1 ? 3.0 : 4.6)) + camera.w * 2.4 / pow(r, 1.5);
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

void main() {
    vec2 uv = (2. * gl_FragCoord.xy - resolution) / resolution.y;
    vec3 eye = camera.z *
               vec3(cos(camera.y) * sin(camera.x), sin(camera.y), cos(camera.y) * cos(camera.x));
    vec3 f = heading.w > 0. ? heading.xyz : normalize(-eye),
         side = normalize(cross(f, vec3(0, 1, 0))), up = cross(side, f);
    vec3 v = normalize(f + .44 * (side * uv.x + up * uv.y)), p = eye, color = vec3(0);
    float L2 = dot(cross(p, v), cross(p, v)), trans = 1.;
    vec3 planets[3];
    for (int i = 0; i < 3; i++) {
        float a = orbitAngle(i);
        planets[i] = vec3(cos(a) * orbitRadius(i), .18, sin(a) * orbitRadius(i));
    }
    if (gridOn != 0) {
        float elevation = clamp(camera.y + .38, -1.4, 1.4);
        vec3 offset = camera.z * vec3(cos(elevation) * sin(camera.x), sin(elevation),
                                      cos(elevation) * cos(camera.x));
        vec3 forward = normalize(-offset), right = normalize(cross(forward, vec3(0, 1, 0)));
        vec3 direction = normalize(forward + .44 * (right * uv.x + cross(right, forward) * uv.y));
        pixel = vec4(drawSheet(offset + vec3(0, -1.9, 0), direction, planets), 1.);
        return;
    }
    for (int k = 0; k < (qualityLevel == 2 ? 420 : qualityLevel == 0 ? 140 : 210); k++) {
        float r = length(p);
        if (r < 1.015) {
            trans = 0.;
            break;
        }
        if (r > 36. && dot(p, v) > 0.)
            break;
        float ds = (qualityLevel == 2   ? .5
                    : qualityLevel == 0 ? 1.5
                                        : 1.) *
                   clamp(.065 * r, .045, 1.7);
        vec3 acc = lensOn != 0 ? -1.5 * L2 * p / pow(r, 5.) : vec3(0);
        vec3 next = p + ds * v + .5 * ds * ds * acc;
        vec3 segment = next - p;
        float seg2 = dot(segment, segment);
        float nearest = 1.1;
        int hit = -1;
        for (int i = 0; i < 3; i++) {
            vec3 oc = p - planets[i];
            float b = dot(oc, segment), c = dot(oc, oc) - pow(planetSize(i), 2.);
            float disc = b * b - seg2 * c;
            if (disc >= 0.) {
                float t = (-b - sqrt(disc)) / seg2;
                if (t >= 0. && t <= 1. && t < nearest) {
                    nearest = t;
                    hit = i;
                }
            }
        }
        vec3 stationColor;
        bool station = stationHit(p, next, 1., 1., nearest, stationColor);
        if (hit >= 0 || station)
            next = p + nearest * segment;
        if (p.y * next.y <= 0. && abs(p.y - next.y) > 1e-6) {
            vec3 q = mix(p, next, p.y / (p.y - next.y));
            float rad = length(q.xz), a = atan(q.z, q.x);
            if (rad > 2.8 && rad < 6.2) {
                float edge = smoothstep(2.8, 3.03, rad) * (1. - smoothstep(4.6, 6.2, rad));
                float phase = a - camera.w * .45 / pow(rad / 3., 1.5);
                float folds = noise(vec2(rad * 8. + sin(phase * 3. + rad * 4.) * .28,
                                         2. * sin(phase) + cos(phase * 2.)));
                float threads = .58 + .42 * sin(rad * 58. + 3. * folds + 1.4 * sin(phase * 3.));
                float heat = clamp((6.2 - rad) / 3.4, 0., 1.);
                vec3 gas = mix(vec3(1., .14, .024), vec3(1., .81, .45), heat * heat);
                float boost =
                    clamp(1. + .55 * dot(normalize(vec3(-q.z, 0, q.x)), normalize(-v)), .5, 1.55);
                color += trans * edge * gas * (.4 + 2.8 * folds * threads) * boost;
                trans *= 1. - .73 * edge;
            }
            for (int i = 0; i < 3; i++) {
                float trail = mod(orbitAngle(i) - a + 8. * PI, 2. * PI);
                float glow = exp(-abs(rad - orbitRadius(i)) * 38.) * exp(-trail * 1.3);
                color += trans * glow * .7 * vec3(.31, .66, .91);
            }
        }
        if (station) {
            color += trans * stationColor;
            trans = 0.;
            break;
        }
        if (hit >= 0) {
            vec3 n = normalize(next - planets[hit]);
            float light = max(0., dot(n, normalize(-planets[hit] + vec3(0, 1, 0))));
            vec3 pigment = hit == 0 ? vec3(.22, .52, .72)
                                    : (hit == 1 ? vec3(.98, .57, .26) : vec3(.48, .76, .69));
            float stripe = .7 + .3 * sin(24. * n.y + 3. * noise(n.xz * 5.));
            color += trans * (pigment * stripe * (.21 + 1.55 * light) +
                              pigment * .55 * pow(1. - max(0., dot(n, -normalize(v))), 3.));
            trans = 0.;
            break;
        }
        float rn = length(next);
        vec3 accNext = lensOn != 0 ? -1.5 * L2 * next / pow(max(rn, .8), 5.) : vec3(0);
        v += .5 * ds * (acc + accNext);
        p = next;
    }
    color += trans * sky(normalize(v));
    pixel = vec4(pow(1. - exp(-color * 1.25), vec3(1. / 2.2)), 1);
}