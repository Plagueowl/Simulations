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

Point embed(double l, double angle) {
    double r = std::sqrt(1 + l * l);
    return {r * std::sin(angle), std::asinh(l), r * std::cos(angle)};
}
void vertex(Point p) {
    glVertex3d(p.x, p.y, p.z);
}
void drop() {
    if (probes.size() == 16)
        probes.erase(probes.begin());
    float phase = float((serial % 5) - 2) * .095f;
    probes.push_back(
        {sideOfObserver * 3.8f, yaw + .32f + phase, .19f, float(++serial), -float(sideOfObserver)});
}
void fireRay() {
    ray.clear();
    rayLength = 0;
    double l = sideOfObserver * 7.,
           u = radialSense * sideOfObserver * std::sqrt(1 - impact * impact / (1 + l * l)),
           angle = .82;
    ray.push_back(embed(l, angle));
    constexpr double h = .025;
    for (int i = 0; i < 1800; i++) {
        double den = 1 + l * l;
        double half = u + .5 * h * impact * impact * l / (den * den);
        double mid = l + .5 * h * half;
        l += h * half;
        den = 1 + l * l;
        angle += h * impact / (1 + mid * mid);
        u = half + .5 * h * impact * impact * l / (den * den);
        ray.push_back(embed(l, angle));
        if (std::abs(l) > 8. && u * l > 0.)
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
        std::remove_if(probes.begin(), probes.end(), [](Probe p) { return std::abs(p.l) > 15; }),
        probes.end());
    rayLength = std::min(double(ray.size()), rayLength + dt * 220.);
}
void gridFrame(int w, int h) {
    glClearColor(.012f, .025f, .042f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    double ar = double(w) / h, top = .40 / std::min(1., ar);
    glFrustum(-top * ar, top * ar, -top, top, 1., 90.);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslated(0, 0, -distanceToHole * 1.75);
    glRotated((pitch + .12) * 180 / pi, 1, 0, 0);
    glRotated(-yaw * 180 / pi, 0, 1, 0);
    auto sheetColor = [](double l) {
        if (l >= 0)
            glColor3f(.12f, .52f, .66f);
        else
            glColor3f(.71f, .37f, .15f);
    };
    for (int i = -20; i <= 20; i++) {
        double l = std::sinh(i * .14);
        sheetColor(l);
        glBegin(GL_LINE_LOOP);
        for (int j = 0; j < 144; j++)
            vertex(embed(l, 2 * pi * j / 144));
        glEnd();
    }
    for (int j = 0; j < 56; j++) {
        glBegin(GL_LINE_STRIP);
        for (int i = -40; i <= 40; i++) {
            double l = std::sinh(i * .07);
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
        double l = sideOfObserver * 7., r = std::sqrt(1 + l * l);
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
    vertex(embed(sideOfObserver * 7., .82));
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
    double x = cos(yaw) * p.x - sin(yaw) * p.z, z = sin(yaw) * p.x + cos(yaw) * p.z;
    double a = pitch + .12, y = cos(a) * p.y - sin(a) * z;
    double depth = distanceToHole * 1.75 - sin(a) * p.y - cos(a) * z;
    double scale = .5 * std::min(w, h) / (.40 * depth);
    return {.5 * w + scale * x, .5 * h - scale * y};
}
bool aimAt(int x, int y, int w, int h) {
    if (w < 2 || h < 2)
        return false;
    const double l = sideOfObserver * 7., r = std::sqrt(1 + l * l), eps = .001;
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
