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
float yaw = .22f, pitch = .12f, distanceToHole = 16;
bool grid = false, combined = false, paused = false, drag = false, running = true;
#include "simulation.h"
#define POV_WORM 1
constexpr bool isWormhole = true;
#include "postcard.h"
#include "planner.h"
int lastX, lastY, startGridX, startGridY;
bool gridGesture = false, gridMoved = false;
const wchar_t *pickNote = L"Click mesh to place camera";
int flightDirection = 0;

struct Control {
    const wchar_t *label;
    int command;
};
const Control controls[] = {{L"Controls [-]", 0},       {L"Planner", 1},
                            {L"Camera POV", 2},         {L"Gravity grid", 3},
                            {L"Place camera", '1'},     {L"Place ship", '2'},
                            {L"Place astronaut", '3'},  {L"Undo object", VK_BACK},
                            {L"Save bookmark", 'B'},    {L"Recall bookmark", 'V'},
                            {L"Save postcard", VK_F12}, {L"Pause / resume", VK_SPACE},
                            {L"Split view", 4},         {L"Fly through / stop", 5},
                            {L"Drop probe", 'D'},       {L"Fire ray", 'F'},
                            {L"Clear ray", 'C'},        {L"Change side", VK_TAB}};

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
    const wchar_t *speed[] = {L"Quarter speed", L"Normal speed", L"Double speed"};
    for (int i = 0; i < 3; ++i)
        option(physics, 920 + i, speed[i], clockRate == i);
    HMENU views = group(L"View"), placement = group(L"Placement"),
          camera = group(L"Camera and bookmarks");
    for (int i = 1; i < int(std::size(controls)); ++i) {
        int action = controls[i].command;
        if (action == VK_SPACE)
            continue;
        HMENU dest = (action <= 4)                                             ? views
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
    if (i == 0) {
        settingsMenu(w);
    } else if (action == 1)
        planning = true;
    else if (action == 2 || action == 3 || action == 4) {
        planning = false;
        grid = action == 3;
        combined = action == 4;
    } else if (action == 5) {
        if (flightDirection)
            flightDirection = 0;
        else {
            planning = false;
            grid = false;
            flightDirection = -sideOfObserver;
            directed = false;
            surfaceSelected = true;
        }
    } else {
        if ((action >= '1' && action <= '3') || action == VK_BACK)
            planning = true;
        if (action == 'D') {
            planning = false;
            grid = false;
        }
        if (action == 'F' || action == 'C') {
            planning = false;
            if (!combined)
                grid = true;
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
    if (chartInput(w, msg, key, data))
        return 0;
    switch (msg) {
    case WM_CLOSE:
        running = false;
        return 0;
    case WM_RBUTTONDOWN: {
        RECT r{};
        GetClientRect(w, &r);
        int x = GET_X_LPARAM(data), left = combined ? r.right / 2 : 0;
        if (!grid && (!combined || x < left)) {
            drop();
            return 0;
        }
        aiming = true;
        SetCapture(w);
        aimAt(x - left, GET_Y_LPARAM(data), r.right - left, r.bottom);
        return 0;
    }
    case WM_RBUTTONUP: {
        if (aiming) {
            RECT r{};
            GetClientRect(w, &r);
            int left = combined ? r.right / 2 : 0;
            bool valid =
                aimAt(GET_X_LPARAM(data) - left, GET_Y_LPARAM(data), r.right - left, r.bottom);
            aiming = false;
            ReleaseCapture();
            if (valid)
                fireRay();
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        RECT r{};
        GetClientRect(w, &r);
        gridGesture = grid || (combined && GET_X_LPARAM(data) >= r.right / 2);
        gridMoved = false;
        startGridX = GET_X_LPARAM(data);
        startGridY = GET_Y_LPARAM(data);
    }
        drag = true;
        SetCapture(w);
        lastX = GET_X_LPARAM(data);
        lastY = GET_Y_LPARAM(data);
        return 0;
    case WM_LBUTTONUP: {
        if (drag && gridGesture && !gridMoved) {
            RECT r{};
            GetClientRect(w, &r);
            int left = combined ? r.right / 2 : 0;
            double l, angle;
            if (pickSheet(GET_X_LPARAM(data) - left, GET_Y_LPARAM(data), r.right - left, r.bottom,
                          l, angle)) {
                flightDirection = 0;
                yaw = float(angle);
                pitch = 0;
                sideOfObserver = l < 0 ? -1 : 1;
                distanceToHole = std::max(.00001f, float(std::abs(l)));
                directed = false;
                pointAt(0, 0, 0);
                surfaceSelected = true;
                pickNote = L"Camera placed: Enter for POV";
            } else
                pickNote = L"Missed mesh: click a colored sheet";
        }
        ReleaseCapture();
        return 0;
    }
    case WM_CAPTURECHANGED:
        aiming = false;
        drag = false;
        return 0;
    case WM_MOUSEMOVE:
        if (aiming) {
            RECT r{};
            GetClientRect(w, &r);
            int left = combined ? r.right / 2 : 0;
            aimAt(GET_X_LPARAM(data) - left, GET_Y_LPARAM(data), r.right - left, r.bottom);
            return 0;
        }
        if (drag) {
            int x = GET_X_LPARAM(data), y = GET_Y_LPARAM(data);
            if (gridGesture) {
                if (!gridMoved && std::hypot(x - startGridX, y - startGridY) < 4.)
                    return 0;
                gridMoved = true;
                gridYaw -= (x - lastX) * .006f;
                gridPitch = std::clamp(gridPitch + (y - lastY) * .005f, -1.35f, 1.35f);
                lastX = x;
                lastY = y;
                return 0;
            }
            if (directed && !grid) {
                lookAz -= (x - lastX) * .005f;
                lookEl = std::clamp(lookEl + (y - lastY) * .005f, -1.54f, 1.54f);
                lastX = x;
                lastY = y;
                return 0;
            }
            yaw -= (x - lastX) * .006f;
            pitch = std::clamp(pitch + (y - lastY) * .005f, -1.35f, 1.35f);
            lastX = x;
            lastY = y;
        }
        return 0;
    case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
        ScreenToClient(w, &pt);
        RECT r{};
        GetClientRect(w, &r);
        if (grid || (combined && pt.x >= r.right / 2)) {
            gridDistance =
                std::clamp(gridDistance - GET_WHEEL_DELTA_WPARAM(key) / 120.f, 7.f, 32.f);
            return 0;
        }
    }
        distanceToHole =
            std::clamp(distanceToHole - GET_WHEEL_DELTA_WPARAM(key) / 120.f, 0.f, 26.f);
        return 0;
    case WM_KEYDOWN:
        if (data & (1L << 30))
            return 0;
        switch (key) {
        case VK_RETURN:
            if (grid || combined) {
                grid = false;
                combined = false;
            }
            break;
        case 'G':
            if (!grid && !combined)
                grid = true;
            else if (grid) {
                grid = false;
                combined = true;
            } else
                combined = false;
            break;
        case 'D':
            drop();
            break;
        case VK_TAB:
            sideOfObserver = -sideOfObserver;
            break;
        case 'F':
            if (grid || combined)
                fireRay();
            break;
        case VK_OEM_4:
            impact = std::max(-2., impact - .1);
            break;
        case VK_OEM_6:
            impact = std::min(2., impact + .1);
            break;
        case 'C':
            ray.clear();
            rayLength = 0;
            outcome = L"ready";
            break;
        case VK_SPACE:
            paused = !paused;
            break;
        case 'R':
            directed = false;
            yaw = .22f;
            pitch = .12f;
            distanceToHole = 16;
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
            throw std::runtime_error("Place scene.frag next to Wormhole.exe");
        const std::string source{std::istreambuf_iterator<char>(in), {}};
        WNDCLASSW wc{};
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = events;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"WormholeObservatory";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassW(&wc);
        HWND w = CreateWindowW(wc.lpszClassName, L"Wormhole POV",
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
             objects = glGetUniformLocation(program, "probes[0]"),
             num = glGetUniformLocation(program, "count");
        GLint qualityUniform = glGetUniformLocation(program, "qualityLevel");
        initChartFont(dc);
        fixtures = {{-.65f, .58f, 4.1f, 1.f}, {1.9f, .32f, 3.7f, 2.f}};
        GLint stations = glGetUniformLocation(program, "stations[0]"),
              countStations = glGetUniformLocation(program, "stationCount"),
              head = glGetUniformLocation(program, "heading");
        bool chartCapture = argc == 3 && std::string(argv[1]) == "--capture-planner";
        bool gridCapture = argc >= 3 && std::string(argv[1]) == "--capture-grid";
        bool splitCapture = argc >= 3 && std::string(argv[1]) == "--capture-combined";
        bool capture = chartCapture || splitCapture || gridCapture ||
                       (argc == 3 && std::string(argv[1]) == "--capture");
        if (splitCapture) {
            combined = true;
            fireRay();
            rayLength = ray.size();
        }
        if (gridCapture) {
            grid = true;
            fireRay();
            rayLength = ray.size();
        }
        if (capture)
            drop();
        if (!isWormhole)
            distanceToHole = 11;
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
                TranslateMessage(&m);
                DispatchMessage(&m);
            }
            if (!running)
                break;
            auto now = steady_clock::now();
            float dt = rates[clockRate] * std::min(.15f, duration<float>(now - last).count());
            last = now;
            if (planning || grid)
                flightDirection = 0;
            if (flightDirection && !paused) {
                float l = sideOfObserver * distanceToHole + flightDirection * 2.f * dt;
                int side = l < 0 ? -1 : 1;
                if (side != sideOfObserver) {
                    lookAz = yaw;
                    lookEl = pitch;
                    directed = true;
                }
                sideOfObserver = side;
                distanceToHole = std::abs(l);
                if (l * flightDirection >= 16.f) {
                    distanceToHole = 16.f;
                    flightDirection = 0;
                }
            }
            if (!paused) {
                time += dt;
                stepSimulation(dt);
            }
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

                if (!grid) {
                    int sceneWidth = combined ? std::max(1, width / 2) : width;
                    glViewport(0, 0, sceneWidth, height);
                    glUseProgram(program);
                    glUniform2f(res, float(sceneWidth), float(height));
                    glUniform4f(cam, yaw, pitch, sideOfObserver * distanceToHole, time);
                    std::array<float, 64> values{};
                    for (size_t i = 0; i < probes.size(); i++) {
                        const auto p = probes[i];
                        values[4 * i] = p.l;
                        values[4 * i + 1] = p.azimuth;
                        values[4 * i + 2] = p.radius;
                        values[4 * i + 3] = std::abs(p.color);
                    }
                    glUniform1i(num, int(probes.size()));
                    if (!probes.empty())
                        glUniform4fv(objects, int(probes.size()), values.data());
                    glBegin(GL_TRIANGLES);
                    glVertex2f(-1, -1);
                    glVertex2f(3, -1);
                    glVertex2f(-1, 3);
                    glEnd();
                }
                if (grid || combined) {
                    int left = combined ? width / 2 : 0;
                    glViewport(left, 0, width - left, height);
                    glEnable(GL_SCISSOR_TEST);
                    glScissor(left, 0, width - left, height);
                    glUseProgram(0);
                    gridFrame(width - left, height);
                    glDisable(GL_SCISSOR_TEST);
                }
                wchar_t title[320]{};
                if (grid || combined)
                    swprintf_s(title, L"%ls | Side %c | b = %+.2f | %ls | %ls",
                               combined ? L"Scene + grid" : L"Wormhole grid",
                               sideOfObserver > 0 ? 'A' : 'B', impact, outcome, pickNote);
                else
                    swprintf_s(title, L"Wormhole POV | Side %c | %zu probes",
                               sideOfObserver > 0 ? 'A' : 'B', probes.size());
                static std::wstring oldTitle;
                if (oldTitle != title || GetWindowTextLengthW(w) == 0) {
                    SetWindowTextW(w, title);
                    oldTitle = title;
                }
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
            MessageBoxA(nullptr, e.what(), "Wormhole", MB_ICONERROR);
        return 1;
    }
}
