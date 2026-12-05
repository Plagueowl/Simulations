#pragma once
#include <array>
#include <cmath>

constexpr double pi = 3.141592653589793;
struct Probe {
    float l, azimuth, radius, color, velocity;
};
std::vector<Probe> probes;
int sideOfObserver = 1, serial = 0;
double impact = .72, rayLength = 0;
int radialSense = -1;
bool aiming = false;
struct Point {
    double x, y, z;
};
std::vector<Point> ray;
const wchar_t *outcome = L"ready";

constexpr double throatHalfLength = 8.;
double flare(double l) {
    return std::copysign(std::max(std::abs(l) - throatHalfLength, 0.), l);
}
double radiusSquared(double l) {
    double q = flare(l);
    return 1.96 + q * q;
}
double surfaceHeight(double l) {
    return std::clamp(l, -throatHalfLength, throatHalfLength) + 1.4 * std::asinh(flare(l) / 1.4);
}
double surfaceDistance(double y) {
    return std::clamp(y, -throatHalfLength, throatHalfLength) + 1.4 * std::sinh(flare(y) / 1.4);
}
Point embed(double l, double angle) {
    double r = std::sqrt(radiusSquared(l));
    return {r * std::sin(angle), surfaceHeight(l), r * std::cos(angle)};
}
void vertex(Point p) {
    glVertex3d(p.x, p.y, p.z);
}
void drop() {
    if (probes.size() == 16)
        probes.erase(probes.begin());
    float phase = float((serial % 5) - 2) * .095f;
    probes.push_back({sideOfObserver * 11.8f, yaw + .32f + phase, .19f, float(++serial),
                      -float(sideOfObserver)});
}
void fireRay() {
    ray.clear();
    rayLength = 0;
    double l = sideOfObserver * 15.,
           u = radialSense * sideOfObserver * std::sqrt(1 - impact * impact / (radiusSquared(l))),
           angle = .82;
    ray.push_back(embed(l, angle));
    constexpr double h = .025;
    for (int i = 0; i < 5000; i++) {
        double den = radiusSquared(l);
        double half = u + .5 * h * impact * impact * flare(l) / (den * den);
        double mid = l + .5 * h * half;
        l += h * half;
        den = radiusSquared(l);
        angle += h * impact / (radiusSquared(mid));
        u = half + .5 * h * impact * impact * flare(l) / (den * den);
        ray.push_back(embed(l, angle));
        if (std::abs(l) > 16. && u * l > 0.)
            break;
    }
    if (paused)
        rayLength = ray.size();
    outcome =
        l * sideOfObserver < 0 ? L"crosses throat" : (l * u > 0 ? L"turns back" : L"near throat");
}
void stepSimulation(float dt) {
    for (auto &p : probes)
        p.l += dt * p.velocity;
    probes.erase(
        std::remove_if(probes.begin(), probes.end(), [](Probe p) { return std::abs(p.l) > 23; }),
        probes.end());
    rayLength = std::min(double(ray.size()), rayLength + dt * 220.);
}
float gridYaw = .22f, gridPitch = .12f, gridDistance = 19;
bool surfaceSelected = false;
void gridFrame(int w, int h) {
    glClearColor(.012f, .025f, .042f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    double ar = double(w) / h, top = .40 / std::min(1., ar);
    glFrustum(-top * ar, top * ar, -top, top, 1., 90.);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslated(0, 0, -gridDistance * 1.75);
    glRotated((gridPitch + .12) * 180 / pi, 1, 0, 0);
    glRotated(-gridYaw * 180 / pi, 0, 1, 0);
    auto sheetColor = [](double l) {
        if (l >= 0)
            glColor3f(.12f, .52f, .66f);
        else
            glColor3f(.71f, .37f, .15f);
    };
    for (int i = -48; i <= 48; i++) {
        double l = surfaceDistance(i * 11.92 / 48.);
        sheetColor(l);
        glBegin(GL_LINE_LOOP);
        for (int j = 0; j < 144; j++)
            vertex(embed(l, 2 * pi * j / 144));
        glEnd();
    }
    for (int j = 0; j < 56; j++) {
        glBegin(GL_LINE_STRIP);
        for (int i = -96; i <= 96; i++) {
            double l = surfaceDistance(i * 11.92 / 96.);
            sheetColor(l);
            vertex(embed(l, 2 * pi * j / 56));
        }
        glEnd();
    }
    glLineWidth(2);
    glColor3f(.99f, .91f, .47f);
    glBegin(GL_LINE_STRIP);
    size_t visible = std::min(ray.size(), static_cast<size_t>(rayLength));
    for (size_t i = 0; i < visible; i++)
        vertex(ray[i]);
    glEnd();
    glLineWidth(1);
    if (aiming) {
        double l = sideOfObserver * 15., r = std::sqrt(radiusSquared(l));
        double u =
            radialSense * sideOfObserver * std::sqrt(std::max(0., 1. - impact * impact / (r * r)));
        Point start = embed(l, .82), tip = embed(l + .001 * u, .82 + .001 * impact / (r * r));
        glColor3f(.5f, 1.f, .65f);
        glLineWidth(3);
        glBegin(GL_LINES);
        vertex(start);
        vertex({start.x + 1200 * (tip.x - start.x), start.y + 1200 * (tip.y - start.y),
                start.z + 1200 * (tip.z - start.z)});
        glEnd();
        glLineWidth(1);
    }
    glPointSize(8);
    glBegin(GL_POINTS);
    if (visible)
        vertex(ray[visible - 1]);
    glColor3f(.99f, .95f, .78f);
    vertex(embed(sideOfObserver * 15., .82));
    if (surfaceSelected) {
        glColor3f(.95f, .35f, .95f);
        vertex(embed(sideOfObserver * distanceToHole, yaw));
    }
    for (auto p : probes) {
        glColor3f(.65f, 1, .72f);
        vertex(embed(p.l, p.azimuth));
    }
    glEnd();
}

struct ScreenPoint {
    double x, y;
};

ScreenPoint projectGrid(Point p, int w, int h) {
    double x = cos(gridYaw) * p.x - sin(gridYaw) * p.z, z = sin(gridYaw) * p.x + cos(gridYaw) * p.z;
    double a = gridPitch + .12, y = cos(a) * p.y - sin(a) * z;
    double depth = gridDistance * 1.75 - sin(a) * p.y - cos(a) * z;
    double scale = .5 * std::min(w, h) / (.40 * depth);
    return {.5 * w + scale * x, .5 * h - scale * y};
}
bool aimAt(int x, int y, int w, int h) {
    if (w < 2 || h < 2)
        return false;
    const double l = sideOfObserver * 15., r = std::sqrt(radiusSquared(l)), eps = .001;
    auto o = projectGrid(embed(l, .82), w, h);
    auto a = projectGrid(embed(l + eps, .82), w, h);
    auto b = projectGrid(embed(l, .82 + eps / r), w, h);
    double ax = a.x - o.x, ay = a.y - o.y, bx = b.x - o.x, by = b.y - o.y;
    double dx = x - o.x, dy = y - o.y, det = ax * by - ay * bx;
    if (std::hypot(dx, dy) < 3 || std::abs(det) < 1e-4 * std::hypot(ax, ay) * std::hypot(bx, by))
        return false;

    double radial = (dx * by - dy * bx) / det, angular = (ax * dy - ay * dx) / det;
    impact = r * angular / std::hypot(radial, angular);
    radialSense = radial * sideOfObserver < 0 ? -1 : 1;
    return true;
}

bool pickSheet(int x, int y, int width, int height, double &location, double &angle) {
    if (width < 2 || height < 2)
        return false;
    auto inverseRotation = [](Point p) {
        double a = gridPitch + .12;
        double y = cos(a) * p.y + sin(a) * p.z, z = -sin(a) * p.y + cos(a) * p.z;
        return Point{cos(gridYaw) * p.x + sin(gridYaw) * z, y,
                     -sin(gridYaw) * p.x + cos(gridYaw) * z};
    };
    double k = .8 / std::min(width, height);
    Point origin = inverseRotation({0, 0, gridDistance * 1.75});
    Point dir = inverseRotation({(x + .5 - width * .5) * k, (height * .5 - y - .5) * k, -1});
    double lo = 1., hi = 90.;
    if (std::abs(dir.y) > 1e-10) {
        double a = (-11.92 - origin.y) / dir.y, b = (11.92 - origin.y) / dir.y;
        lo = std::max(lo, std::min(a, b));
        hi = std::min(hi, std::max(a, b));
    } else if (std::abs(origin.y) > 11.92)
        return false;
    if (lo >= hi)
        return false;
    auto at = [&](double t) {
        return Point{origin.x + t * dir.x, origin.y + t * dir.y, origin.z + t * dir.z};
    };
    auto residual = [&](double t) {
        Point p = at(t);
        return std::hypot(p.x, p.z) - 1.4 * std::cosh(flare(p.y) / 1.4);
    };
    double start = lo, v = residual(lo);
    for (double end = lo; end < hi;) {
        end = std::min(hi, end + .025);
        double next = residual(end);
        if (v * next <= 0) {
            double a = start, b = end;
            for (int j = 0; j < 30; j++) {
                double m = (a + b) * .5;
                if (v * residual(m) > 0)
                    a = m;
                else
                    b = m;
            }
            Point p = at((a + b) * .5);
            location = surfaceDistance(p.y);
            angle = std::atan2(p.x, p.z);
            return true;
        }
        start = end;
        v = next;
    }
    return false;
}
