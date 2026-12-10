extern "C" {
__constant__ double observer[2];
}
struct State {
    double r, v, th, w, phi, t;
};
__device__ State add(State x, State k, double h) {
    return {x.r + h * k.r, x.v + h * k.v,     x.th + h * k.th,
            x.w + h * k.w, x.phi + h * k.phi, x.t + h * k.t};
}
__device__ State slope(State s, double a, double l, double q) {
    double r = s.r, d = r * r - 2 * r + a * a, p = r * r + a * a - a * l;
    double sn = sin(s.th), cs = cos(s.th), ss = fmax(sn * sn, 1e-14);
    return {s.v,
            2 * r * p - (r - 1) * (q + (l - a) * (l - a)),
            s.w,
            cs * sn * (l * l / (ss * ss) - a * a),
            -(l / ss + a * (p / d - 1)),
            (r * r + a * a) * p / d + a * (l - a * ss)};
}
__device__ double4 point(double r, double th, double phi, double t) {
    return make_double4(r * sin(th) * cos(phi), r * sin(th) * sin(phi), r * cos(th), t);
}
__device__ void integrate(double x, double y, double a, double inc, int pixel, int pixels, int bins,
                          float *hist, float *orders, unsigned long long *brightest, int wanted,
                          double4 *path, int *count) {
    double r = observer[0], sn = sin(inc), cs = cos(inc), norm = sqrt(1 + x * x + y * y);
    double d = r * r - 2 * r + a * a, sigma = r * r + a * a * cs * cs;
    double A = (r * r + a * a) * (r * r + a * a) - a * a * d * sn * sn;
    double angular = sqrt(A / sigma) * sn * x / norm;
    double energy = sqrt(sigma * d / A) + 2 * a * r / A * angular;
    double l = angular / energy, w = -sqrt(sigma) * y / (norm * energy);
    double q = w * w + cs * cs * (l * l / (sn * sn) - a * a);
    double p = r * r + a * a - a * l;
    State s = {r, -sqrt(fmax(0., p * p - d * (q + (l - a) * (l - a)))), inc, w, observer[1], 0};
    double horizon = 1 + sqrt(1 - a * a);
    int crossing = 0, used = 0;
    for (int j = 0; j < 9000; j++) {
        if (path && j % 2 == 0)
            path[used++] = point(s.r, s.th, s.phi, s.t);
        double h = fmin(.003, .025 / s.r);
        State k = slope(s, a, l, q), m = slope(add(s, k, h / 2), a, l, q);
        State v = slope(add(s, m, h / 2), a, l, q), z = slope(add(s, v, h), a, l, q);
        State b = add(add(add(add(s, k, h / 6), m, h / 3), v, h / 3), z, h / 6);
        if (b.r < horizon + .025 || b.r > observer[0] + 10 || !isfinite(b.t) || b.t > 240)
            break;
        double equ = 1.5707963267948966;
        if ((s.th - equ) * (b.th - equ) < 0) {
            double u = (equ - s.th) / (b.th - s.th), rhit = s.r + u * (b.r - s.r),
                   phi = s.phi + u * (b.phi - s.phi);
            double t = s.t + u * (b.t - s.t),
                   separation = (rhit - 7) * (rhit - 7) + 14 * rhit * (1 - cos(phi - .65));
            float amplitude = (float)exp(-separation / (2 * .65 * .65));
            int bin = (int)floor(t);
            if (path && crossing == wanted) {
                path[used++] = point(rhit, equ, phi, t);
                *count = used;
                return;
            }
            if (hist && bin >= 0 && bin < bins && amplitude > 1e-20f) {
                hist[bin * pixels + pixel] += amplitude;
                int key = min(crossing, 3) * bins + bin;
                if (orders)
                    atomicAdd(orders + key, amplitude);
                if (brightest)
                    atomicMax(brightest + key,
                              ((unsigned long long)__float_as_uint(amplitude) << 32) |
                                  (unsigned)pixel);
            }
            crossing++;
        }
        s = b;
    }
}
extern "C" __global__ void trace(float *hist, float *orders, unsigned long long *brightest, int n,
                                 int bins, double a, double inc, double zoom, double cx,
                                 double cy) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= n * n)
        return;
    integrate(cx + zoom * (2 * (i % n + .5) / n - 1), cy + zoom * (1 - 2 * (i / n + .5) / n), a,
              inc, i, n * n, bins, hist, orders, brightest, -1, 0, 0);
}
extern "C" __global__ void record(double x, double y, double a, double inc, int wanted,
                                  double4 *path, int *count) {
    if (threadIdx.x == 0)
        integrate(x, y, a, inc, 0, 0, 0, 0, 0, 0, wanted, path, count);
}
