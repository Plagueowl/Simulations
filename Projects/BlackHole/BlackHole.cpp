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
float yaw = .22f, pitch = .21f, distanceToHole = 22;
bool grid = false, lens = true, paused = false, drag = false, running = true;
int lastX, lastY;
LRESULT CALLBACK events(HWND w, UINT msg, WPARAM key, LPARAM data) {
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
            yaw -= (x - lastX) * .006f;
            pitch = std::clamp(pitch + (y - lastY) * .005f, -1.35f, 1.35f);
            lastX = x;
            lastY = y;
        }
        return 0;
    case WM_MOUSEWHEEL:
        distanceToHole =
            std::clamp(distanceToHole - GET_WHEEL_DELTA_WPARAM(key) / 120.f, 10.f, 32.f);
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
        HWND w = CreateWindowW(wc.lpszClassName,
                               L"Black Hole  |  Drag orbit   Wheel zoom   G grid-only view   L "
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
             gr = glGetUniformLocation(program, "gridOn"),
             le = glGetUniformLocation(program, "lensOn");
        bool gridCapture = argc >= 3 && std::string(argv[1]) == "--capture-grid";
        bool capture = gridCapture || (argc == 3 && std::string(argv[1]) == "--capture");
        if (gridCapture)
            grid = true;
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
            if (!paused)
                time += std::min(.15f, duration<float>(now - last).count());
            last = now;
            RECT r{};
            GetClientRect(w, &r);
            int width = r.right, height = r.bottom;
            if (!width || !height || IsIconic(w)) {
                WaitMessage();
                continue;
            }
            glViewport(0, 0, width, height);
            glUniform2f(res, float(width), float(height));
            glUniform4f(cam, yaw, pitch, distanceToHole, time);
            glUniform1i(gr, grid);
            glUniform1i(le, lens);
            glBegin(GL_TRIANGLES);
            glVertex2f(-1, -1);
            glVertex2f(3, -1);
            glVertex2f(-1, 3);
            glEnd();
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
            MessageBoxA(nullptr, e.what(), "Black Hole", MB_ICONERROR);
        return 1;
    }
}
