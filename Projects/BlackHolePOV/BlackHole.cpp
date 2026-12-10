#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
using namespace std::chrono;
namespace fs = std::filesystem;
template <class F> F glProc(const char *name) {
    auto p = wglGetProcAddress(name);
    if (!p || reinterpret_cast<uintptr_t>(p) < 4 || reinterpret_cast<intptr_t>(p) == -1)
        throw std::runtime_error(std::string("Missing OpenGL function ") + name);
    return reinterpret_cast<F>(p);
}
#define ENTRY(ret, name, ...) auto name = glProc<ret(APIENTRY *)(__VA_ARGS__)>(#name)
float yaw = .22f, pitch = .21f, distanceToHole = 22;
bool grid = false, lens = true, paused = false, drag = false, running = true;
#define POV_WORM 0
constexpr bool isWormhole = false;
int sideOfObserver = 1;
#include "postcard.h"
#include "planner.h"
int spinPercent = 70;
#include "kerr_view.h"
double iscoForSpin(int percent) {
    const double a = percent / 100.;
    const double z1 = 1. + std::cbrt(1. - a * a) * (std::cbrt(1. + a) + std::cbrt(1. - a));
    const double z2 = std::sqrt(3. * a * a + z1 * z1);
    const double offset = std::sqrt(std::max(0., (3. - z1) * (3. + z1 + 2. * z2)));
    return 3. + z2 - std::copysign(offset, a);
}
double manualEdgeM = 0.;
double innerDiskRadius() { return iscoForSpin(spinPercent); }
double emittingEdge() { return std::max(manualEdgeM, innerDiskRadius()); }

void showSpin(HWND w) {
    wchar_t title[100];
    swprintf_s(title, L"Black Hole POV  |  spin a/M = %+.2f  |  ISCO %.2f M  |  edge %.2f M (%ls)",
               spinPercent / 100., innerDiskRadius(), emittingEdge(),
               manualEdgeM == 0. ? L"auto" : L"manual");
    SetWindowTextW(w, title);
}
void setSpin(HWND w, int percent) {
    spinPercent = std::clamp(percent, -95, 95);
    if (flash.active) {
        flash.dirty = true;
        flash.clock = 0;
    }
    showSpin(w);
}
void adjustEdge(HWND w, double delta) {
    manualEdgeM = std::clamp(emittingEdge() + delta, innerDiskRadius(), 12.);
    showSpin(w);
}
void selectIsco(HWND w, double target) {
    int best = 0;
    for (int percent = -95; percent <= 95; ++percent)
        if (std::abs(iscoForSpin(percent) - target) < std::abs(iscoForSpin(best) - target))
            best = percent;
    manualEdgeM = 0.;
    setSpin(w, best);
}
int lastX, lastY;

struct Control {
    const wchar_t *label;
    int command;
};
const Control controls[] = {{L"Controls [-]", 0},
                            {L"Planner", 1},
                            {L"Camera POV", 2},
                            {L"Gravity grid", 3},
                            {L"Place camera", '1'},
                            {L"Place ship", '2'},
                            {L"Place astronaut", '3'},
                            {L"Undo object", VK_BACK},
                            {L"Save bookmark", 'B'},
                            {L"Recall bookmark", 'V'},
                            {L"Save postcard", VK_F12},
                            {L"Pause / resume", VK_SPACE},
                            {L"Toggle lensing", 'L'},
                            {L"Reset view", 'R'},
                            {L"Kerr flash paths (K)", 'K'}};

int renderQuality = 1, clockRate = 1;
const float rates[] = {.25f, 1.f, 2.f};
constexpr SIZE sizes[] = {{960, 540}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
void positionGear(HWND w) {
    RECT r{};
    GetClientRect(w, &r);
    SetWindowPos(GetDlgItem(w, 700), nullptr, std::max(0L, r.right - 48), 8, 40, 34, SWP_NOZORDER);
}
void setupControls(HWND w) {
    HWND gear = CreateWindowW(L"BUTTON", L"\u2699", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 40,
                              34, w, (HMENU)700, GetModuleHandleW(nullptr), nullptr);
    static HFONT font = CreateFontW(-23, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0,
                                    L"Segoe UI Symbol");
    SendMessageW(gear, WM_SETFONT, (WPARAM)font, TRUE);
    positionGear(w);
}
void settingsMenu(HWND w) {
    HMENU menu = CreatePopupMenu();
    auto group = [&](const wchar_t *name) {
        HMENU sub = CreatePopupMenu();
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, name);
        return sub;
    };
    auto option = [](HMENU m, int id, const wchar_t *label, bool selected = false) {
        AppendMenuW(m, MF_STRING | (selected ? MF_CHECKED : 0), id, label);
    };
    RECT r{};
    GetClientRect(w, &r);
    HMENU size = group(L"Window resolution");
    for (int i = 0; i < int(std::size(sizes)); ++i) {
        wchar_t label[36];
        swprintf_s(label, L"%ld \u00d7 %ld", sizes[i].cx, sizes[i].cy);
        option(size, 900 + i, label, r.right == sizes[i].cx && r.bottom == sizes[i].cy);
    }
    HMENU quality = group(L"Ray-tracing quality");
    const wchar_t *levels[] = {L"Fast", L"Balanced", L"Fine"};
    for (int i = 0; i < 3; ++i)
        option(quality, 910 + i, levels[i], renderQuality == i);
    HMENU physics = group(L"Physics and time");
    option(physics, 711, L"Paused", paused);
    HMENU spinMenu = group(L"Kerr spin (a/M)");
    constexpr int presets[] = {-95, -50, 0, 50, 70, 95};
    for (int v : presets) {
        wchar_t item[24];
        swprintf_s(item, L"%+.2f", v / 100.);
        option(spinMenu, 1100 + v, item, v == spinPercent);
    }
    HMENU iscoMenu = group(L"Set ISCO radius (adjusts spin)");
    for (int radius = 2; radius <= 9; ++radius) {
        wchar_t item[40];
        swprintf_s(item, L"Approx. %d M", radius);
        option(iscoMenu, 1200 + radius, item);
    }
    HMENU edgeMenu = group(L"Emitting disk inner edge");
    option(edgeMenu, 1220, L"Follow ISCO", manualEdgeM == 0.);
    option(edgeMenu, 1221, L"Move inward 0.25 M (,)");
    option(edgeMenu, 1222, L"Move outward 0.25 M (.)");
    const wchar_t *speed[] = {L"Quarter speed", L"Normal speed", L"Double speed"};
    for (int i = 0; i < 3; ++i)
        option(physics, 920 + i, speed[i], clockRate == i);
    HMENU views = group(L"View"), placement = group(L"Placement"),
          camera = group(L"Camera and bookmarks");
    for (int i = 1; i < int(std::size(controls)); ++i) {
        int action = controls[i].command;
        if (action == VK_SPACE)
            continue;
        HMENU dest = (action <= 4 || action == 'K')                            ? views
                     : ((action >= '1' && action <= '3') || action == VK_BACK) ? placement
                     : (action == 'L' || action == 'F' || action == 'C' || action == 'D') ? physics
                                                                                          : camera;
        option(dest, 700 + i, controls[i].label);
    }
    RECT anchor{};
    GetWindowRect(GetDlgItem(w, 700), &anchor);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_TOPALIGN, anchor.right,
                            anchor.bottom, 0, w, nullptr);
    DestroyMenu(menu);
    if (id)
        SendMessageW(w, WM_COMMAND, id, 0);
}
void controlClick(HWND w, int i) {
    int action = controls[i].command;
    if (action == 1 || action == 2 || action == 3 || (action >= '1' && action <= '3'))
        flash.active = false;
    if (i == 0) {
        settingsMenu(w);
    } else if (action == 1)
        planning = true;
    else if (action == 2 || action == 3) {
        planning = false;
        grid = action == 3;
    } else {
        if ((action >= '1' && action <= '3') || action == VK_BACK)
            planning = true;
        if (action == 'L' || action == 'R') {
            planning = false;
            grid = false;
        }
        SendMessageW(w, WM_KEYDOWN, action, 0);
    }
    SetFocus(w);
}

LRESULT CALLBACK events(HWND w, UINT msg, WPARAM key, LPARAM data) {
    if (msg == WM_SIZE && GetDlgItem(w, 700))
        positionGear(w);
    if (msg == WM_COMMAND) {
        int id = LOWORD(key);
        if (id >= 1202 && id <= 1209) {
            selectIsco(w, id - 1200);
            return 0;
        }
        if (id == 1220) {
            manualEdgeM = 0.;
            showSpin(w);
            return 0;
        }
        if (id == 1221 || id == 1222) {
            adjustEdge(w, id == 1221 ? -.25 : .25);
            return 0;
        }
        if (id >= 1005 && id <= 1195) {
            setSpin(w, id - 1100);
            return 0;
        }
        if (id >= 900 && id < 905) {
            if (IsZoomed(w))
                ShowWindow(w, SW_RESTORE);
            SIZE size = sizes[id - 900];
            RECT bounds = {0, 0, size.cx, size.cy};
            AdjustWindowRectEx(&bounds, GetWindowLongW(w, GWL_STYLE), FALSE,
                               GetWindowLongW(w, GWL_EXSTYLE));
            SetWindowPos(w, nullptr, 0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top,
                         SWP_NOMOVE | SWP_NOZORDER);
            return 0;
        }
        if (id >= 910 && id <= 912) {
            renderQuality = id - 910;
            return 0;
        }
        if (id >= 920 && id <= 922) {
            clockRate = id - 920;
            return 0;
        }
    }
    if (msg == WM_COMMAND && LOWORD(key) >= 700 && LOWORD(key) < 700 + std::size(controls)) {
        controlClick(w, LOWORD(key) - 700);
        return 0;
    }
    if (msg == WM_KEYDOWN && key == VK_F12 && !(data & (1L << 30))) {
        takePhoto = true;
        return 0;
    }
    if (msg == WM_KEYDOWN && (key == VK_OEM_COMMA || key == VK_OEM_PERIOD)) {
        adjustEdge(w, key == VK_OEM_COMMA ? -.25 : .25);
        return 0;
    }
    if (msg == WM_KEYDOWN && (key == VK_OEM_4 || key == VK_OEM_6)) {
        setSpin(w, spinPercent + (key == VK_OEM_6 ? 5 : -5));
        return 0;
    }
    if (msg == WM_KEYDOWN && key == 'K' && !(data & (1L << 30))) {
        if (flash.active)
            flash.active = false;
        else
            flash.enter();
        return 0;
    }
    if (flash.active) {
        if (msg == WM_KEYDOWN) {
            switch (key) {
            case VK_ESCAPE:
                flash.active = false;
                break;
            case 'P':
                flash.active = false;
                planning = true;
                break;
            case VK_SPACE:
                if (!(data & (1L << 30)))
                    paused = !paused;
                break;
            case VK_LEFT:
                flash.clock = std::max(0.f, flash.clock - 1);
                break;
            case VK_RIGHT:
                flash.clock = std::min(flash.duration, flash.clock + 1);
                break;
            case 'R':
                flash.clock = 0;
                break;
            }
            return 0;
        }
        if (msg == WM_LBUTTONDOWN) {
            drag = true;
            SetCapture(w);
            lastX = GET_X_LPARAM(data);
            lastY = GET_Y_LPARAM(data);
            return 0;
        }
        if (msg == WM_MOUSEMOVE && drag) {
            int x = GET_X_LPARAM(data), y = GET_Y_LPARAM(data);
            flash.angle += (x - lastX) * .008f;
            flash.tilt = std::clamp(flash.tilt + (y - lastY) * .008f, -1.56f, 1.56f);
            lastX = x;
            lastY = y;
            return 0;
        }
        if (msg == WM_LBUTTONUP) {
            drag = false;
            ReleaseCapture();
            return 0;
        }
        if (msg == WM_MOUSEWHEEL) {
            flash.zoom = std::clamp(flash.zoom * powf(1.15f, GET_WHEEL_DELTA_WPARAM(key) / 120.f),
                                    .12f, 3.f);
            return 0;
        }
    }
    if (!flash.active && chartInput(w, msg, key, data))
        return 0;
    switch (msg) {
    case WM_CLOSE:
        running = false;
        return 0;
    case WM_LBUTTONDOWN:
        drag = true;
        SetCapture(w);
        lastX = GET_X_LPARAM(data);
        lastY = GET_Y_LPARAM(data);
        return 0;
    case WM_LBUTTONUP:
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        drag = false;
        return 0;
    case WM_MOUSEMOVE:
        if (drag) {
            int x = GET_X_LPARAM(data), y = GET_Y_LPARAM(data);
            if (directed && !grid && !(key & MK_SHIFT)) {
                lookAz -= (x - lastX) * .005f;
                lookEl = std::clamp(lookEl + (y - lastY) * .005f, -1.54f, 1.54f);
                lastX = x;
                lastY = y;
                return 0;
            }
            if (key & MK_SHIFT)
                directed = false;
            yaw -= (x - lastX) * .006f;
            pitch = std::clamp(pitch + (y - lastY) * .005f, -1.35f, 1.35f);
            lastX = x;
            lastY = y;
        }
        return 0;
    case WM_MOUSEWHEEL:
        distanceToHole =
            std::clamp(distanceToHole - GET_WHEEL_DELTA_WPARAM(key) / 120.f, 1.16f, 32.f);
        return 0;
    case WM_KEYDOWN:
        if (data & (1L << 30))
            return 0;
        switch (key) {
        case 'G':
            grid = !grid;
            break;
        case 'L':
            lens = !lens;
            break;
        case VK_SPACE:
            paused = !paused;
            break;
        case 'R':
            directed = false;
            yaw = .22f;
            pitch = .21f;
            distanceToHole = 22;
            break;
        case VK_ESCAPE:
            running = false;
        }
        return 0;
    }
    return DefWindowProcW(w, msg, key, data);
}
int main(int argc, char **argv) {
    try {
        wchar_t path[32768];
        GetModuleFileNameW(nullptr, path, 32768);
        std::ifstream in(fs::path(path).parent_path() / L"scene.frag");
        if (!in)
            throw std::runtime_error("Place scene.frag next to BlackHole.exe");
        const std::string source{std::istreambuf_iterator<char>(in), {}};
        WNDCLASSW wc{};
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = events;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"BlackHoleObservatory";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassW(&wc);
        HWND w = CreateWindowW(wc.lpszClassName, L"Black Hole POV",
                               WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                               1152, 720, nullptr, nullptr, wc.hInstance, nullptr);
        if (!w)
            throw std::runtime_error("Window creation failed");
        HDC dc = GetDC(w);
        PIXELFORMATDESCRIPTOR fmt{};
        fmt.nSize = sizeof(fmt);
        fmt.nVersion = 1;
        fmt.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        fmt.iPixelType = PFD_TYPE_RGBA;
        fmt.cColorBits = 32;
        if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &fmt), &fmt))
            throw std::runtime_error("Pixel format failed");
        HGLRC ctx = wglCreateContext(dc);
        if (!wglMakeCurrent(dc, ctx))
            throw std::runtime_error("OpenGL initialization failed");
        ENTRY(GLuint, glCreateShader, GLenum);
        ENTRY(void, glShaderSource, GLuint, GLsizei, const char *const *, const GLint *);
        ENTRY(void, glCompileShader, GLuint);
        ENTRY(void, glGetShaderiv, GLuint, GLenum, GLint *);
        ENTRY(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei *, char *);
        ENTRY(GLuint, glCreateProgram, void);
        ENTRY(void, glAttachShader, GLuint, GLuint);
        ENTRY(void, glLinkProgram, GLuint);
        ENTRY(void, glGetProgramiv, GLuint, GLenum, GLint *);
        ENTRY(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei *, char *);
        ENTRY(void, glUseProgram, GLuint);
        ENTRY(void, glUniform4fv, GLint, GLsizei, const GLfloat *);
        ENTRY(GLint, glGetUniformLocation, GLuint, const char *);
        ENTRY(void, glUniform1i, GLint, GLint);
        ENTRY(void, glUniform1f, GLint, GLfloat);
        ENTRY(void, glUniform2f, GLint, GLfloat, GLfloat);
        ENTRY(void, glUniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat);
        GLuint program = glCreateProgram();
        auto attach = [&](GLenum type, const char *code) {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &code, nullptr);
            glCompileShader(s);
            GLint ok = 0;
            glGetShaderiv(s, 0x8B81, &ok);
            if (!ok) {
                char log[8192]{};
                glGetShaderInfoLog(s, sizeof log, nullptr, log);
                throw std::runtime_error(log);
            }
            glAttachShader(program, s);
        };
        attach(0x8B31, "#version 330 compatibility\nvoid main(){gl_Position=gl_Vertex;}");
        attach(0x8B30, source.c_str());
        glLinkProgram(program);
        GLint ok = 0;
        glGetProgramiv(program, 0x8B82, &ok);
        if (!ok) {
            char log[8192]{};
            glGetProgramInfoLog(program, sizeof log, nullptr, log);
            throw std::runtime_error(log);
        }
        glUseProgram(program);
        auto res = glGetUniformLocation(program, "resolution"),
             cam = glGetUniformLocation(program, "camera"),
             gr = glGetUniformLocation(program, "gridOn"),
             le = glGetUniformLocation(program, "lensOn");
        GLint qualityUniform = glGetUniformLocation(program, "qualityLevel");
        initChartFont(dc);
        fixtures = {{-.65f, .58f, 4.1f, 1.f}, {1.9f, .32f, 3.7f, 2.f}};
        GLint stations = glGetUniformLocation(program, "stations[0]"),
              countStations = glGetUniformLocation(program, "stationCount"),
              head = glGetUniformLocation(program, "heading");
        bool spinCapture = argc >= 4 && (std::string(argv[1]) == "--capture-spin" ||
                                         std::string(argv[1]) == "--capture-shadow");
        bool shadowCapture = spinCapture && std::string(argv[1]) == "--capture-shadow";
        if (spinCapture)
            spinPercent = std::clamp(std::stoi(argv[3]), -95, 95);
        GLint spinUniform = glGetUniformLocation(program, "spinPercent");
        GLint diskUniform = glGetUniformLocation(program, "diskInnerM");
        GLint shadowUniform = glGetUniformLocation(program, "shadowTest");
        if (argc == 2 && std::string(argv[1]) == "--check-spin-controls") {
            SendMessageW(w, WM_COMMAND, 1005, 0);
            if (spinPercent != -95 || std::abs(innerDiskRadius() - 8.859) > 0.002)
                return 1;
            SendMessageW(w, WM_COMMAND, 1100, 0);
            if (spinPercent != 0 || std::abs(innerDiskRadius() - 6.) > .00001)
                return 1;
            SendMessageW(w, WM_KEYDOWN, VK_OEM_6, 0);
            if (spinPercent != 5)
                return 1;
            SendMessageW(w, WM_KEYDOWN, VK_OEM_4, 0);
            if (spinPercent != 0)
                return 1;
            SendMessageW(w, WM_COMMAND, 1195, 0);
            if (spinPercent != 95 || std::abs(innerDiskRadius() - 1.937) > .002)
                return 1;
            SendMessageW(w, WM_COMMAND, 1206, 0);
            if (spinPercent != 0 || emittingEdge() != 6.)
                return 1;
            SendMessageW(w, WM_KEYDOWN, VK_OEM_PERIOD, 0);
            if (spinPercent != 0 || emittingEdge() != 6.25)
                return 1;
            SendMessageW(w, WM_COMMAND, 1221, 0);
            if (emittingEdge() != 6.)
                return 1;
            SendMessageW(w, WM_COMMAND, 1203, 0);
            if (std::abs(emittingEdge() - 3.) > .03 || manualEdgeM != 0.)
                return 1;
            SendMessageW(w, WM_COMMAND, 1222, 0);
            SendMessageW(w, WM_COMMAND, 1220, 0);
            if (emittingEdge() != innerDiskRadius())
                return 1;
            std::puts("PASS: gear presets, both bracket keys, three ISCO radii.");
            return 0;
        }
        bool chartCapture = argc == 3 && std::string(argv[1]) == "--capture-planner";
        bool gridCapture = argc >= 3 && std::string(argv[1]) == "--capture-grid";
        bool flashCapture = argc == 3 && std::string(argv[1]) == "--capture-kerr";
        if (flashCapture)
            flash.enter();
        bool capture = spinCapture || flashCapture || chartCapture || gridCapture ||
                       (argc == 3 && std::string(argv[1]) == "--capture");
        if (gridCapture)
            grid = true;
        if (!isWormhole)
            distanceToHole = 11;
        if (spinCapture && argc >= 5)
            distanceToHole = std::clamp(std::stof(argv[4]), 1.16f, 32.f);
        if (spinCapture && argc >= 6)
            pitch = std::clamp(std::stof(argv[5]), -1.55f, 1.55f);
        if (spinCapture && argc >= 7)
            manualEdgeM = std::clamp(std::stod(argv[6]), 0., 12.);
        if (spinCapture)
            paused = true;
        showSpin(w);
        if (capture)
            planning = chartCapture;
        if (!capture) {
            setupControls(w);
            ShowWindow(w, SW_SHOW);
        }
        auto last = steady_clock::now();
        float time = (gridCapture && argc == 4) ? std::stof(argv[3]) : 0.f;
        while (running) {
            MSG m{};
            while (PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_KEYDOWN && IsChild(w, m.hwnd) &&
                    (m.wParam == VK_OEM_4 || m.wParam == VK_OEM_6 || m.wParam == VK_OEM_COMMA ||
                     m.wParam == VK_OEM_PERIOD)) {
                    SendMessageW(w, WM_KEYDOWN, m.wParam, m.lParam);
                    continue;
                }
                TranslateMessage(&m);
                DispatchMessage(&m);
            }
            if (!running)
                break;
            auto now = steady_clock::now();
            if (!paused)
                time += rates[clockRate] * std::min(.15f, duration<float>(now - last).count());
            last = now;
            RECT r{};
            GetClientRect(w, &r);
            int width = r.right, height = r.bottom;
            if (!width || !height || IsIconic(w)) {
                WaitMessage();
                continue;
            }
            if (planning) {
                glViewport(0, 0, width, height);
                glUseProgram(0);
                drawChart(width, height);
            } else {
                glViewport(0, 0, width, height);
                glUseProgram(program);
                glUniform1i(qualityUniform, renderQuality);
                glUniform1i(spinUniform, spinPercent);
                glUniform1f(diskUniform, float(emittingEdge()));
                glUniform1i(shadowUniform, shadowCapture ? 1 : 0);
                glUniform4f(head, cosf(lookEl) * sinf(lookAz), sinf(lookEl),
                            cosf(lookEl) * cosf(lookAz), directed ? 1.f : 0.f);
                glUniform1i(countStations, int(fixtures.size()));
                std::array<float, 48> packed{};
                for (size_t i = 0; i < fixtures.size(); ++i) {
                    auto s = fixtures[i];
                    packed[4 * i] = s.x;
                    packed[4 * i + 1] = s.y;
                    packed[4 * i + 2] = s.z;
                    packed[4 * i + 3] = s.kind;
                }
                if (!fixtures.empty())
                    glUniform4fv(stations, int(fixtures.size()), packed.data());
                glUniform2f(res, float(width), float(height));
                glUniform4f(cam, yaw, pitch, distanceToHole, time);
                glUniform1i(gr, grid);
                glUniform1i(le, lens);
                glBegin(GL_TRIANGLES);
                glVertex2f(-1, -1);
                glVertex2f(3, -1);
                glVertex2f(-1, 3);
                glEnd();
            }
            if (capture) {
                std::vector<unsigned char> rgb(size_t(width) * height * 3);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
                std::ofstream out(argv[2], std::ios::binary);
                out << "P6\n" << width << " " << height << "\n255\n";
                for (int y = height - 1; y >= 0; --y)
                    out.write(reinterpret_cast<char *>(rgb.data() + size_t(y) * width * 3),
                              width * 3);
                if (!out)
                    throw std::runtime_error("Image write failed");
                std::printf("%s\n", glGetString(GL_RENDERER));
                break;
            }
            if (takePhoto) {
                takePhoto = false;
                try {
                    savePostcard(width, height, fs::path(path).parent_path() / "Postcards");
                    status = "Postcard saved in build/Postcards.";
                } catch (const std::exception &e) {
                    MessageBoxA(w, e.what(), "Postcard", MB_ICONERROR);
                }
            }
            SwapBuffers(dc);
            Sleep(1);
        }
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(ctx);
        ReleaseDC(w, dc);
        DestroyWindow(w);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        if (argc == 1)
            MessageBoxA(nullptr, e.what(), "Black Hole", MB_ICONERROR);
        return 1;
    }
}
