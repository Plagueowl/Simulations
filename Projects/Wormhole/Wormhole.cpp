#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <GL/gl.h>
#include <algorithm>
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
float yaw = .22f, pitch = .12f, distanceToHole = 8;
bool grid = false, combined = false, paused = false, drag = false, running = true;
#include "simulation.h"
int lastX, lastY;
LRESULT CALLBACK events(HWND w, UINT msg, WPARAM key, LPARAM data) {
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
            yaw -= (x - lastX) * .006f;
            pitch = std::clamp(pitch + (y - lastY) * .005f, -1.35f, 1.35f);
            lastX = x;
            lastY = y;
        }
        return 0;
    case WM_MOUSEWHEEL:
        distanceToHole =
            std::clamp(distanceToHole - GET_WHEEL_DELTA_WPARAM(key) / 120.f, 5.f, 14.f);
        return 0;
    case WM_KEYDOWN:
        if (data & (1L << 30))
            return 0;
        switch (key) {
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
            yaw = .22f;
            pitch = .12f;
            distanceToHole = 8;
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
        HWND w = CreateWindowW(wc.lpszClassName,
                               L"Wormhole  |  Drag orbit   Wheel zoom   G grid-only view   L "
                               L"lensing   Space pause   R reset",
                               WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1152, 720,
                               nullptr, nullptr, wc.hInstance, nullptr);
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
        bool gridCapture = argc >= 3 && std::string(argv[1]) == "--capture-grid";
        bool splitCapture = argc >= 3 && std::string(argv[1]) == "--capture-combined";
        bool capture =
            splitCapture || gridCapture || (argc == 3 && std::string(argv[1]) == "--capture");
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
        if (!capture)
            ShowWindow(w, SW_SHOW);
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
            float dt = std::min(.15f, duration<float>(now - last).count());
            last = now;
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
            glViewport(0, 0, width, height);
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
                swprintf_s(title,
                           L"%ls | Side %c | b = %+.2f | %ls | F fire   [ ] aim   Right-drag aim / "
                           L"release fire   G view   Space pause",
                           combined ? L"Scene + grid" : L"Wormhole grid",
                           sideOfObserver > 0 ? 'A' : 'B', impact, outcome);
            else
                swprintf_s(title,
                           L"Wormhole | Side %c | %zu probes | D drop   Tab change side   G grid   "
                           L"Drag orbit   Wheel zoom   Space pause",
                           sideOfObserver > 0 ? 'A' : 'B', probes.size());
            static std::wstring oldTitle;
            if (oldTitle != title) {
                SetWindowTextW(w, title);
                oldTitle = title;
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
