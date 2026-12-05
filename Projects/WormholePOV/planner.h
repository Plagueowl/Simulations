#pragma once
#include <array>
#include <cmath>
struct Fixture {
    float x, y, z, kind;
};
static_assert(sizeof(Fixture) == 4 * sizeof(float));
struct FlightPose {
    float az, el, dist, lookAz, lookEl;
    int side;
    bool directed;
};
bool planning = true, directed = false, bookmarked = false;
float lookAz = 0, lookEl = 0, deck = .45f;
int brush = 1;
FlightPose bookmark{};
std::vector<Fixture> fixtures;
std::string status = "Choose Camera, Ship or Astronaut, then click the grid.";
GLuint fontBase = 0;
constexpr float chartRange = isWormhole ? 10.f : 17.f;
float observerRadius() {
    return isWormhole ? float(std::sqrt(radiusSquared(distanceToHole))) : distanceToHole;
}
Fixture cameraPoint() {
    float r = observerRadius();
    return {r * std::cos(pitch) * std::sin(yaw), r * std::sin(pitch),
            r * std::cos(pitch) * std::cos(yaw), 0};
}

float chartYaw = .44f, chartPitch = .66f, chartZoom = 1.f;
bool orbiting = false, placing = false, hover = false;
int mouseX = 0, mouseY = 0, startY = 0;
float startHeight = 0;
Fixture pending{};
struct Pixel {
    float x, y;
};
float mapScale(int w, int h) {
    return std::max(1.f, std::min(w * .32f, h * .38f) * chartZoom / chartRange);
}
Pixel project(Fixture p, int w, int h) {
    float right = cosf(chartYaw) * p.x - sinf(chartYaw) * p.z;
    float depthAxis = sinf(chartYaw) * p.x + cosf(chartYaw) * p.z;
    float s = mapScale(w, h);
    return {w * .5f + s * right,
            h * .51f + s * (depthAxis * sinf(chartPitch) - p.y * cosf(chartPitch))};
}
Fixture pickPlane(int x, int y, int w, int h, float height) {
    float s = mapScale(w, h), right = (x - w * .5f) / s;
    float depthAxis = ((y - h * .51f) / s + height * cosf(chartPitch)) / sinf(chartPitch);
    return {right * cosf(chartYaw) + depthAxis * sinf(chartYaw), height,
            depthAxis * cosf(chartYaw) - right * sinf(chartYaw), 0};
}
bool inGrid(Fixture p) {
    return std::abs(p.x) <= chartRange && std::abs(p.z) <= chartRange;
}
void pointAt(float x, float y, float z) {
    auto c = cameraPoint();
    x -= c.x;
    y -= c.y;
    z -= c.z;
    if (std::hypot(std::hypot(x, z), y) < .01f)
        return;
    lookAz = std::atan2(x, z);
    lookEl = std::clamp(std::atan2(y, std::hypot(x, z)), -1.54f, 1.54f);
    directed = true;
}
void deploy(float x, float y, float z) {
    float r = std::hypot(std::hypot(x, z), y);
    if (r < (isWormhole ? 1.415f : 1.16f)) {
        status = "Inside the exclusion circle. Choose a point farther out.";
        return;
    }
    if (brush == 1) {
        yaw = std::atan2(x, z);
        pitch = std::asin(std::clamp(y / r, -.9999f, .9999f));
        distanceToHole = isWormhole ? float(throatHalfLength) + std::sqrt(r * r - 1.96f) : r;
        directed = false;
        status = "Camera placed. Right-click a target or press Enter for POV.";
    } else {
        if (r < (isWormhole ? 1.75f : 1.85f)) {
            status = "Station too close to the throat or horizon.";
            return;
        }
        if (fixtures.size() >= 12) {
            status = "12 stations deployed. Backspace to undo.";
            return;
        }
        fixtures.push_back({x, y, z, float(sideOfObserver * (brush - 1))});
        status = "Station deployed. Right-click its marker to aim the camera.";
    }
}
void aimFromChart(int x, int y, int w, int h) {
    auto target = pickPlane(x, y, w, h, deck);
    float closest = 14.f;
    for (const auto &f : fixtures) {
        if (f.kind * sideOfObserver <= 0)
            continue;
        auto p = project(f, w, h);
        float d = std::hypot(x - p.x, y - p.y);
        if (d < closest) {
            closest = d;
            target = f;
        }
    }
    if (!inGrid(target))
        return;
    pointAt(target.x, target.y, target.z);
    status = "Heading set. Enter for the camera view.";
}
void storePose() {
    bookmark = {yaw, pitch, distanceToHole, lookAz, lookEl, sideOfObserver, directed};
    bookmarked = true;
    status = "Viewpoint bookmarked. V recalls it.";
}
void recallPose() {
    if (!bookmarked) {
        status = "Press B to bookmark a viewpoint first.";
        return;
    }
    yaw = bookmark.az;
    pitch = bookmark.el;
    distanceToHole = bookmark.dist;
    lookAz = bookmark.lookAz;
    lookEl = bookmark.lookEl;
    sideOfObserver = bookmark.side;
    directed = bookmark.directed;
    status = "Bookmarked viewpoint restored.";
}
void initChartFont(HDC dc) {
    fontBase = glGenLists(96);
    HFONT font =
        CreateFontA(-15, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
    auto old = SelectObject(dc, font);
    wglUseFontBitmapsA(dc, 32, 96, fontBase);
    SelectObject(dc, old);
    DeleteObject(font);
}
void label(float x, float y, const std::string &s) {
    glRasterPos2f(x, y);
    glListBase(fontBase - 32);
    glCallLists(GLsizei(s.size()), GL_UNSIGNED_BYTE, s.data());
}
void line(float x, float y, float xx, float yy) {
    glBegin(GL_LINES);
    glVertex2f(x, y);
    glVertex2f(xx, yy);
    glEnd();
}
void ring(float x, float y, float r, bool filled = false) {
    glBegin(filled ? GL_TRIANGLE_FAN : GL_LINE_LOOP);
    if (filled)
        glVertex2f(x, y);
    for (int i = 0; i <= (filled ? 96 : 95); ++i) {
        float a = float(i) * .06544985f;
        glVertex2f(x + r * cosf(a), y + r * sinf(a));
    }
    glEnd();
}
void drawChart(int w, int h) {
    glClearColor(.018f, .033f, .052f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    auto segment = [&](Fixture a, Fixture b) {
        auto p = project(a, w, h), q = project(b, w, h);
        line(p.x, p.y, q.x, q.y);
    };
    auto marker = [&](Fixture p, const char *name, float radius) {
        auto screen = project(p, w, h), foot = project({p.x, 0, p.z, 0}, w, h);
        line(foot.x, foot.y, screen.x, screen.y);
        ring(foot.x, foot.y, 3);
        ring(screen.x, screen.y, radius, true);
        label(screen.x + 8, screen.y - 6, name);
    };
    float extent = chartRange;
    glColor3f(.14f, .22f, .26f);
    for (int i = -int(extent); i <= int(extent); ++i) {
        float n = float(i);
        segment({n, 0, -extent, 0}, {n, 0, extent, 0});
        segment({-extent, 0, n, 0}, {extent, 0, n, 0});
    }
    glColor3f(.60f, .31f, .31f);
    segment({0, 0, 0, 0}, {extent, 0, 0, 0});
    glColor3f(.35f, .68f, .51f);
    segment({0, -4, 0, 0}, {0, 5, 0, 0});
    glColor3f(.28f, .52f, .78f);
    segment({0, 0, 0, 0}, {0, 0, extent, 0});
    for (auto axis : std::array<Fixture, 3>{{{extent, 0, 0, 0}, {0, 5, 0, 0}, {0, 0, extent, 0}}}) {
        auto p = project(axis, w, h);
        label(p.x + 4, p.y, axis.x ? "X" : axis.y ? "Y" : "Z");
    }
    glColor3f(.90f, .56f, .27f);
    for (int plane = 0; plane < 3; ++plane) {
        glBegin(GL_LINE_LOOP);
        for (int j = 0; j < 72; ++j) {
            float a = j * .08726646f, c = cosf(a), v = sinf(a);
            auto p = project({plane == 1 ? 0.f : c,
                              plane == 0   ? 0.f
                              : plane == 1 ? c
                                           : v,
                              plane == 2 ? 0.f : v, 0},
                             w, h);
            glVertex2f(p.x, p.y);
        }
        glEnd();
    }
    for (auto f : fixtures)
        if (f.kind * sideOfObserver > 0) {
            bool ship = std::abs(f.kind) == 1;
            glColor3f(.96f, ship ? .66f : .86f, ship ? .32f : .59f);
            marker(f, ship ? "Ship" : "Astronaut", 5);
        }
    auto eye = cameraPoint();
    glColor3f(.38f, .92f, .95f);
    marker(eye, "POV", 6);
    float a = directed ? lookAz : yaw + 3.14159265f, e = directed ? lookEl : -pitch;
    for (float delta : {-.24f, .24f})
        segment(eye, {eye.x + 2 * sinf(a + delta) * cosf(e), eye.y + 2 * sinf(e),
                      eye.z + 2 * cosf(a + delta) * cosf(e), 0});
    if (hover && !orbiting) {
        auto p = placing ? pending : pickPlane(mouseX, mouseY, w, h, deck);
        if (inGrid(p)) {
            glColor3f(.66f, 1.f, .51f);
            marker(p, placing ? "Release to place" : "", 3);
            char coords[120];
            snprintf(coords, sizeof coords, "X %+.2f    Y %+.2f    Z %+.2f", p.x, p.y, p.z);
            label(18, 68, coords);
        }
    }
    glColor3f(.84f, .91f, .94f);
    label(18, 24, isWormhole ? "WORMHOLE   /   FLIGHT PLANNER" : "BLACK HOLE   /   FLIGHT PLANNER");
    char header[220];
    snprintf(header, sizeof header,
             "1 Camera   2 Ship   3 Astronaut     |     Placing: %s     Height: %+.2f   (wheel)    "
             " Side: %c",
             brush == 1   ? "Camera"
             : brush == 2 ? "Ship"
                          : "Astronaut",
             deck, sideOfObserver > 0 ? 'A' : 'B');
    label(18, 46, header);
    glColor3f(.56f, .76f, .79f);
    label(18, h - 34, status);
    label(18, h - 13,
          "G wormhole surface   Left-drag height   Middle-drag orbit   Ctrl+wheel zoom   "
          "Right-click aim   Enter POV");
}
bool chartKey(WPARAM k) {
    if (k == 'P' || (planning && k == VK_RETURN)) {
        planning = !planning;
        if (!planning) {
            if (!directed)
                pointAt(0, 0, 0);
            grid = false;
#if POV_WORM
            combined = false;
#endif
        }
        return true;
    }
    if (k == 'B') {
        storePose();
        return true;
    }
    if (k == 'V') {
        recallPose();
        return true;
    }
    if (!planning)
        return false;
    if (k == 'G') {
        planning = false;
        grid = true;
        combined = false;
        return true;
    }
    if (k >= '1' && k <= '3') {
        brush = int(k - '0');
        return true;
    }
    if (k == VK_BACK) {
        if (!fixtures.empty())
            fixtures.pop_back();
        return true;
    }
    if (k == VK_TAB && isWormhole) {
        sideOfObserver = -sideOfObserver;
        return true;
    }
    if (k == VK_SPACE) {
        paused = !paused;
        return true;
    }
    if (k == VK_ESCAPE) {
        planning = false;
        grid = false;
        return true;
    }
    return true;
}
bool chartInput(HWND w, UINT msg, WPARAM key, LPARAM data) {
    if (planning && (placing || orbiting) && msg == WM_KEYDOWN) {
        if (key == VK_ESCAPE) {
            placing = orbiting = false;
            ReleaseCapture();
        }
        return true;
    }
    if (msg == WM_KEYDOWN && !(data & (1L << 30)) && chartKey(key))
        return true;
    if (!planning)
        return false;
    RECT r{};
    GetClientRect(w, &r);
    int width = r.right, height = r.bottom;
    int x = GET_X_LPARAM(data), y = GET_Y_LPARAM(data);
    if (msg == WM_CAPTURECHANGED) {
        placing = orbiting = false;
        return false;
    }
    if (msg == WM_MOUSELEAVE) {
        hover = false;
        return true;
    }
    if (msg == WM_MBUTTONDOWN && !placing) {
        orbiting = true;
        mouseX = x;
        mouseY = y;
        SetCapture(w);
        return true;
    }
    if (msg == WM_MBUTTONUP && orbiting) {
        orbiting = false;
        ReleaseCapture();
        return true;
    }
    if (msg == WM_MOUSEMOVE) {
        if (orbiting) {
            chartYaw -= (x - mouseX) * .008f;
            chartPitch = std::clamp(chartPitch + (y - mouseY) * .007f, .17f, 1.38f);
        }
        if (placing)
            pending.y = std::clamp(startHeight +
                                       (startY - y) / (mapScale(width, height) * cosf(chartPitch)),
                                   -chartRange, chartRange);
        mouseX = x;
        mouseY = y;
        if (!hover) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, w, 0};
            TrackMouseEvent(&track);
            hover = true;
        }
        return true;
    }
    if (msg == WM_MOUSEWHEEL) {
        if (placing || orbiting)
            return true;
        float steps = float(GET_WHEEL_DELTA_WPARAM(key)) / 120.f;
        if (GET_KEYSTATE_WPARAM(key) & MK_CONTROL)
            chartZoom = std::clamp(chartZoom * powf(1.12f, steps), .55f, 3.f);
        else
            deck = std::clamp(deck + .25f * steps, -chartRange, chartRange);
        return true;
    }
    if (msg == WM_LBUTTONDOWN && !orbiting) {
        pending = pickPlane(x, y, width, height, deck);
        if (!inGrid(pending))
            return true;
        placing = true;
        hover = true;
        mouseX = x;
        mouseY = startY = y;
        startHeight = deck;
        SetCapture(w);
        return true;
    }
    if (msg == WM_LBUTTONUP && placing) {
        pending.y =
            std::clamp(startHeight + (startY - y) / (mapScale(width, height) * cosf(chartPitch)),
                       -chartRange, chartRange);
        placing = false;
        ReleaseCapture();
        deploy(pending.x, pending.y, pending.z);
        return true;
    }
    if (msg == WM_RBUTTONDOWN && !placing && !orbiting) {
        aimFromChart(x, y, width, height);
        return true;
    }
    return false;
}
