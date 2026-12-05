#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <GL/gl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "shaders.hpp"

namespace {

constexpr GLenum vertexShader = 0x8B31, fragmentShader = 0x8B30;
constexpr GLenum compileStatus = 0x8B81, linkStatus = 0x8B82, infoLogLength = 0x8B84;
constexpr GLenum framebuffer = 0x8D40, readFramebuffer = 0x8CA8, drawFramebuffer = 0x8CA9;
constexpr GLenum colorAttachment = 0x8CE0, framebufferComplete = 0x8CD5;
constexpr GLenum programPointSize = 0x8642, clampToEdge = 0x812F;
constexpr int filmSize = 512, photons = 90000;
constexpr int sidebarWidth = 288;

#define GL_FUNCTIONS(X)                                                                            \
    X(GLuint, CreateShader, (GLenum))                                                              \
    X(void, ShaderSource, (GLuint, GLsizei, const char *const *, const GLint *))                   \
    X(void, CompileShader, (GLuint))                                                               \
    X(void, GetShaderiv, (GLuint, GLenum, GLint *))                                                \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *))                                \
    X(void, DeleteShader, (GLuint))                                                                \
    X(GLuint, CreateProgram, ())                                                                   \
    X(void, AttachShader, (GLuint, GLuint))                                                        \
    X(void, LinkProgram, (GLuint))                                                                 \
    X(void, GetProgramiv, (GLuint, GLenum, GLint *))                                               \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *))                               \
    X(void, UseProgram, (GLuint))                                                                  \
    X(GLint, GetUniformLocation, (GLuint, const char *))                                           \
    X(void, Uniform1i, (GLint, GLint))                                                             \
    X(void, Uniform1f, (GLint, GLfloat))                                                           \
    X(void, Uniform2f, (GLint, GLfloat, GLfloat))                                                  \
    X(void, Uniform3fv, (GLint, GLsizei, const GLfloat *))                                         \
    X(void, GenVertexArrays, (GLsizei, GLuint *))                                                  \
    X(void, BindVertexArray, (GLuint))                                                             \
    X(void, GenFramebuffers, (GLsizei, GLuint *))                                                  \
    X(void, BindFramebuffer, (GLenum, GLuint))                                                     \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                         \
    X(GLenum, CheckFramebufferStatus, (GLenum))                                                    \
    X(void, BlitFramebuffer,                                                                       \
      (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum))

template <class T> T glFunction(const char *name) {
    PROC address = wglGetProcAddress(name);
    const auto value = reinterpret_cast<INT_PTR>(address);
    return value > 3 || value < -1 ? reinterpret_cast<T>(address) : nullptr;
}

struct GL {
#define DECLARE(result, name, args) result(APIENTRY *name) args = nullptr;
    GL_FUNCTIONS(DECLARE)
#undef DECLARE

    void load() {
#define LOAD(result, name, args)                                                                   \
    name = glFunction<decltype(name)>("gl" #name);                                                 \
    if (!name)                                                                                     \
        throw std::runtime_error("Missing OpenGL function gl" #name);
        GL_FUNCTIONS(LOAD)
#undef LOAD
    }
};

struct Vec {
    float x, y, z;
};
Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
Vec operator*(Vec a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
Vec unit(Vec v) {
    return v * (1.f / std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
}
Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Camera {
    Vec eye{};
    float yaw = 0, pitch = 0;

    Vec forward() const {
        return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    }
    Vec right() const {
        return {std::cos(yaw), 0, std::sin(yaw)};
    }
    void move(Vec delta) {
        eye = eye + delta;
        eye.y = std::max(.15f, eye.y);
    }
    void preset(int index) {
        constexpr Vec positions[] = {{.25f, 3.55f, 8.7f},
                                     {-4.15f, 2.7f, 3.6f},
                                     {-.36f, 2.95f, 4.35f},
                                     {4.72f, 2.77f, 3.35f}};
        constexpr Vec targets[] = {
            {0, .61f, -.42f}, {-2.48f, .75f, -.2f}, {0, .48f, .1f}, {2.64f, 1.04f, -.35f}};
        eye = positions[index];
        const Vec aim = unit(targets[index] - eye);
        yaw = std::atan2(aim.x, -aim.z);
        pitch = std::asin(aim.y);
    }
};

struct State {
    Camera camera;
    Vec light{-2.5f, 3.8f, -2.2f};
    float brightness = .64f, scale = .7f;
    bool caustics = true, dispersion = true;

    State() {
        camera.preset(0);
    }
};

class Renderer {
    struct Program {
        GLuint id;
        GLint light, power, dispersion, eye, right, up, forward, size, caustics, photons;
    };
    struct Target {
        GLuint texture = 0, buffer = 0;
        int width = 0, height = 0;
    };

    HWND window;
    HDC dc = nullptr;
    HGLRC context = nullptr;
    GL gl;
    Program screen{}, scatter{};
    Target film, image;
    Vec formerLight{};
    bool formerDispersion = false, filmReady = false;

    GLuint compile(GLenum type, const char *code) {
        GLuint shader = gl.CreateShader(type);
        gl.ShaderSource(shader, 1, &code, nullptr);
        gl.CompileShader(shader);
        GLint ok = 0;
        gl.GetShaderiv(shader, compileStatus, &ok);
        if (!ok) {
            GLint length = 0;
            gl.GetShaderiv(shader, infoLogLength, &length);
            std::string error(std::max(1, length), '\0');
            gl.GetShaderInfoLog(shader, length, nullptr, error.data());
            throw std::runtime_error("OpenGL shader compilation failed:\n" + error);
        }
        return shader;
    }

    Program makeProgram(const char *vertex, const char *fragment) {
        const GLuint vs = compile(vertexShader, vertex), fs = compile(fragmentShader, fragment);
        const GLuint id = gl.CreateProgram();
        gl.AttachShader(id, vs);
        gl.AttachShader(id, fs);
        gl.LinkProgram(id);
        gl.DeleteShader(vs);
        gl.DeleteShader(fs);
        GLint ok = 0;
        gl.GetProgramiv(id, linkStatus, &ok);
        if (!ok) {
            GLint length = 0;
            gl.GetProgramiv(id, infoLogLength, &length);
            std::string error(std::max(1, length), '\0');
            gl.GetProgramInfoLog(id, length, nullptr, error.data());
            throw std::runtime_error("OpenGL program linking failed:\n" + error);
        }

        std::array<float, 96> starts{}, ends{};
        std::array<Vec, 16> vertices{};
        for (int i = 0; i < 16; ++i) {
            const float s = 1.13f / (2.85f - (i & 8 ? 1.f : -1.f));
            const float x = i & 1 ? s : -s, y = i & 2 ? s : -s, z = i & 4 ? s : -s;
            const float a = x * std::cos(.33f) + z * std::sin(.33f);
            const float b = z * std::cos(.33f) - x * std::sin(.33f);
            vertices[i] = {2.62f + a, 1.17f + y * std::cos(.16f) - b * std::sin(.16f),
                           -.35f + y * std::sin(.16f) + b * std::cos(.16f)};
        }
        size_t offset = 0;
        for (int i = 0; i < 16; ++i) {
            for (int bit = 1; bit <= 8; bit *= 2) {
                if (i & bit)
                    continue;
                const Vec a = vertices[i], b = vertices[i | bit];
                starts[offset] = a.x;
                ends[offset++] = b.x;
                starts[offset] = a.y;
                ends[offset++] = b.y;
                starts[offset] = a.z;
                ends[offset++] = b.z;
            }
        }
        gl.UseProgram(id);
        const auto uniform = [&](const char *name) { return gl.GetUniformLocation(id, name); };
        gl.Uniform3fv(uniform("uA[0]"), 32, starts.data());
        gl.Uniform3fv(uniform("uB[0]"), 32, ends.data());
        return {id,
                uniform("uLight"),
                uniform("uPower"),
                uniform("uDispersion"),
                uniform("uEye"),
                uniform("uRight"),
                uniform("uUp"),
                uniform("uForward"),
                uniform("uSize"),
                uniform("uCaustics"),
                uniform("uPhotons")};
    }

    void resize(Target &target, int width, int height) {
        if (width == target.width && height == target.height)
            return;
        if (!target.texture) {
            glGenTextures(1, &target.texture);
            gl.GenFramebuffers(1, &target.buffer);
        }
        target.width = width;
        target.height = height;
        glBindTexture(GL_TEXTURE_2D, target.texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, clampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, clampToEdge);
        gl.BindFramebuffer(framebuffer, target.buffer);
        gl.FramebufferTexture2D(framebuffer, colorAttachment, GL_TEXTURE_2D, target.texture, 0);
        if (gl.CheckFramebufferStatus(framebuffer) != framebufferComplete) {
            throw std::runtime_error("Could not allocate an OpenGL render target.");
        }
    }

    void vector(GLint location, Vec v) {
        const float values[] = {v.x, v.y, v.z};
        gl.Uniform3fv(location, 1, values);
    }
    void use(const Program &program, const State &state) {
        gl.UseProgram(program.id);
        vector(program.light, state.light);
        gl.Uniform1f(program.power, state.brightness);
        gl.Uniform1i(program.dispersion, state.dispersion);
    }

  public:
    explicit Renderer(HWND viewport) : window(viewport) {}
    ~Renderer() {
        if (context) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(context);
        }
        if (dc)
            ReleaseDC(window, dc);
    }

    void initialize() {
        dc = GetDC(window);
        PIXELFORMATDESCRIPTOR format{};
        format.nSize = sizeof(format);
        format.nVersion = 1;
        format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        format.iPixelType = PFD_TYPE_RGBA;
        format.cColorBits = 32;
        const int index = ChoosePixelFormat(dc, &format);
        if (index && SetPixelFormat(dc, index, &format))
            context = wglCreateContext(dc);
        if (!context || !wglMakeCurrent(dc, context)) {
            throw std::runtime_error("Could not initialize the OpenGL window.");
        }

        using CreateContext = HGLRC(WINAPI *)(HDC, HGLRC, const int *);
        if (const auto create = glFunction<CreateContext>("wglCreateContextAttribsARB")) {
            const int attributes[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};
            if (HGLRC core = create(dc, nullptr, attributes)) {
                if (wglMakeCurrent(dc, core)) {
                    wglDeleteContext(context);
                    context = core;
                } else {
                    wglDeleteContext(core);
                    wglMakeCurrent(dc, context);
                }
            }
        }
        gl.load();
        GLuint array = 0;
        gl.GenVertexArrays(1, &array);
        gl.BindVertexArray(array);
        glEnable(programPointSize);
        glDisable(GL_DITHER);
        screen = makeProgram(shaders::screenVertex, shaders::screenFragment);
        scatter = makeProgram(shaders::photonVertex, shaders::photonFragment);
        resize(film, filmSize, filmSize);
    }

    void draw(const State &state, int width, int height, bool present = true) {
        const Vec delta = formerLight - state.light;
        if (state.caustics &&
            (!filmReady || delta.x || delta.y || delta.z || formerDispersion != state.dispersion)) {
            gl.BindFramebuffer(framebuffer, film.buffer);
            glViewport(0, 0, filmSize, filmSize);
            glClearColor(0, 0, 0, 0);
            glClear(GL_COLOR_BUFFER_BIT);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            use(scatter, state);
            glDrawArrays(GL_POINTS, 0, photons);
            glDisable(GL_BLEND);
            formerLight = state.light;
            formerDispersion = state.dispersion;
            filmReady = true;
        }
        resize(image, std::max(1, int(width * state.scale)),
               std::max(1, int(height * state.scale)));
        gl.BindFramebuffer(framebuffer, image.buffer);
        glViewport(0, 0, image.width, image.height);
        use(screen, state);
        const auto &camera = state.camera;
        vector(screen.eye, camera.eye);
        vector(screen.forward, camera.forward());
        vector(screen.right, camera.right());
        vector(screen.up, cross(camera.right(), camera.forward()));
        gl.Uniform2f(screen.size, float(image.width), float(image.height));
        gl.Uniform1i(screen.caustics, state.caustics);
        gl.Uniform1i(screen.photons, 0);
        glBindTexture(GL_TEXTURE_2D, film.texture);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        if (present) {
            gl.BindFramebuffer(drawFramebuffer, 0);
            gl.BlitFramebuffer(0, 0, image.width, image.height, 0, 0, width, height,
                               GL_COLOR_BUFFER_BIT, GL_LINEAR);
            SwapBuffers(dc);
        }
    }

    unsigned checksum() {
        std::vector<unsigned char> pixels(size_t(image.width) * image.height * 4);
        gl.BindFramebuffer(readFramebuffer, image.buffer);
        glReadPixels(0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        unsigned hash = 2166136261u;
        for (auto value : pixels)
            hash = (hash ^ value) * 16777619u;
        return hash;
    }
};

enum Control {
    lightX = 100,
    lightY,
    lightZ,
    brightness,
    resetLight,
    camera0,
    camera1,
    camera2,
    camera3,
    caustics,
    dispersion,
    resolution
};

struct App {
    State state;
    HWND viewport = nullptr, window = nullptr;
    std::array<HWND, 4> sliders{}, labels{};
    POINT dragStart{};
    bool dragging = false, dragLight = false, dirty = true;

    void syncSliders() {
        const float values[] = {state.light.x, state.light.y, state.light.z, state.brightness};
        const wchar_t *names[] = {L"Left / right", L"Height", L"Back / front", L"Brightness"};
        for (size_t i = 0; i < sliders.size(); ++i) {
            SendMessage(sliders[i], TBM_SETPOS, TRUE, LONG(std::lround(values[i] * 100)));
            wchar_t label[80];
            swprintf_s(label, L"%ls   %.2f", names[i], values[i]);
            SetWindowText(labels[i], label);
        }
    }

    void updateLight(Vec delta) {
        state.light = state.light + delta;
        state.light.x = std::clamp(state.light.x, -6.f, 6.f);
        state.light.y = std::clamp(state.light.y, .45f, 6.f);
        state.light.z = std::clamp(state.light.z, -6.f, 6.f);
        syncSliders();
        dirty = true;
    }

    void controls(int x) {
        const auto add = [&](const wchar_t *cls, const wchar_t *title, DWORD style, int left,
                             int top, int width, int height, int id = 0) {
            HWND control = CreateWindowW(
                cls, title, WS_CHILD | WS_VISIBLE | style, x + left, top, width, height, window,
                reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandle(nullptr), nullptr);
            SendMessage(control, WM_SETFONT, WPARAM(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            return control;
        };
        add(L"STATIC", L"CAUSTICS  |  OPTICS LAB", 0, 15, 14, 255, 22);
        add(L"STATIC", L"Warm-white orb", 0, 15, 48, 255, 20);
        constexpr int minimum[] = {-600, 45, -600, 5};
        constexpr int maximum[] = {600, 600, 600, 150};
        for (int i = 0; i < 4; ++i) {
            labels[i] = add(L"STATIC", L"", 0, 15, 75 + i * 47, 252, 18);
            sliders[i] = add(TRACKBAR_CLASS, L"", WS_TABSTOP | TBS_NOTICKS | TBS_HORZ, 12,
                             92 + i * 47, 258, 26, lightX + i);
            SendMessage(sliders[i], TBM_SETRANGEMIN, FALSE, minimum[i]);
            SendMessage(sliders[i], TBM_SETRANGEMAX, TRUE, maximum[i]);
            SendMessage(sliders[i], TBM_SETPAGESIZE, 0, 20);
        }
        add(L"BUTTON", L"Reset light", WS_TABSTOP, 15, 274, 106, 27, resetLight);
        add(L"STATIC", L"Camera presets", 0, 15, 320, 252, 18);
        const wchar_t *presets[] = {L"Overview", L"Prism", L"Sphere", L"Tesseract"};
        for (int i = 0; i < 4; ++i) {
            add(L"BUTTON", presets[i], WS_TABSTOP, 15 + (i % 2) * 126, 342 + (i / 2) * 32, 119, 27,
                camera0 + i);
        }
        add(L"BUTTON", L"Show floor caustics", WS_TABSTOP | BS_AUTOCHECKBOX, 15, 419, 245, 24,
            caustics);
        add(L"BUTTON", L"Glass dispersion", WS_TABSTOP | BS_AUTOCHECKBOX, 15, 448, 245, 24,
            dispersion);
        CheckDlgButton(window, caustics, BST_CHECKED);
        CheckDlgButton(window, dispersion, BST_CHECKED);
        add(L"STATIC", L"Render resolution", 0, 15, 489, 118, 20);
        HWND quality =
            add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, 142, 484, 118, 130, resolution);
        for (const wchar_t *name : {L"Low", L"Medium", L"High"}) {
            SendMessage(quality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        }
        SendMessage(quality, CB_SETCURSEL, 1, 0);
        add(L"STATIC",
            L"Drag to look. Scroll or W/S to move.\nA/D strafe. Q/E descend or rise.\nShift-drag "
            L"or right-drag to move the orb.\n\nThe tesseract is a 3D projection\nof a 4D cube, "
            L"rendered as glass struts.",
            0, 15, 527, 260, 104);
        syncSliders();
    }

    void layout(int width, int height) {
        const int viewWidth = std::max(1, width - sidebarWidth);
        RECT previous{};
        GetWindowRect(viewport, &previous);
        const int offset = viewWidth - (previous.right - previous.left);
        MoveWindow(viewport, 0, 0, viewWidth, height, TRUE);
        for (HWND child = GetWindow(window, GW_CHILD); child;
             child = GetWindow(child, GW_HWNDNEXT)) {
            if (child == viewport)
                continue;
            RECT r{};
            GetWindowRect(child, &r);
            POINT position{r.left, r.top};
            ScreenToClient(window, &position);
            SetWindowPos(child, nullptr, position.x + offset, position.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER);
        }
        dirty = true;
    }

    void command(int id, int event) {
        if (id == resetLight) {
            State defaults;
            state.light = defaults.light;
            state.brightness = defaults.brightness;
            syncSliders();
        } else if (id >= camera0 && id <= camera3) {
            state.camera.preset(id - camera0);
            SetFocus(viewport);
        } else if (id == caustics || id == dispersion) {
            state.caustics = IsDlgButtonChecked(window, caustics) == BST_CHECKED;
            state.dispersion = IsDlgButtonChecked(window, dispersion) == BST_CHECKED;
        } else if (id == resolution && event == CBN_SELCHANGE) {
            constexpr float scales[] = {.45f, .7f, 1.f};
            const auto selected = SendDlgItemMessage(window, resolution, CB_GETCURSEL, 0, 0);
            if (selected >= 0 && selected < 3)
                state.scale = scales[selected];
        }
        dirty = true;
    }
};

App *appFor(HWND window, UINT message, LPARAM data) {
    if (message == WM_NCCREATE) {
        const auto create = reinterpret_cast<CREATESTRUCT *>(data);
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    return reinterpret_cast<App *>(GetWindowLongPtr(window, GWLP_USERDATA));
}

LRESULT CALLBACK viewportEvents(HWND window, UINT message, WPARAM key, LPARAM data) {
    App *app = appFor(window, message, data);
    if (!app)
        return DefWindowProc(window, message, key, data);
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        app->dirty = true;
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        SetFocus(window);
        SetCapture(window);
        app->dragStart = {GET_X_LPARAM(data), GET_Y_LPARAM(data)};
        app->dragging = true;
        app->dragLight = message == WM_RBUTTONDOWN || (key & MK_SHIFT);
        return 0;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        if (GetCapture() == window)
            ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        app->dragging = false;
        return 0;
    case WM_MOUSEMOVE:
        if (app->dragging) {
            POINT point{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
            const float dx = float(point.x - app->dragStart.x),
                        dy = float(point.y - app->dragStart.y);
            app->dragStart = point;
            auto &camera = app->state.camera;
            if (app->dragLight) {
                const Vec ahead{std::sin(camera.yaw), 0, -std::cos(camera.yaw)};
                app->updateLight(camera.right() * (dx * .016f) + ahead * (-dy * .016f));
            } else {
                camera.yaw += dx * .004f;
                camera.pitch = std::clamp(camera.pitch - dy * .004f, -1.52f, 1.52f);
            }
            app->dirty = true;
        }
        return 0;
    case WM_MOUSEWHEEL:
        app->state.camera.move(app->state.camera.forward() * (GET_WHEEL_DELTA_WPARAM(key) * .006f));
        app->dirty = true;
        return 0;
    case WM_KEYDOWN:
        if (key == VK_ESCAPE)
            PostMessage(app->window, WM_CLOSE, 0, 0);
        if (key >= '1' && key <= '4')
            app->command(camera0 + int(key - '1'), BN_CLICKED);
        return 0;
    }
    return DefWindowProc(window, message, key, data);
}

LRESULT CALLBACK mainEvents(HWND window, UINT message, WPARAM key, LPARAM data) {
    App *app = appFor(window, message, data);
    switch (message) {
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    case WM_GETMINMAXINFO: {
        auto info = reinterpret_cast<MINMAXINFO *>(data);
        info->ptMinTrackSize = {720, 690};
        return 0;
    }
    case WM_SIZE:
        if (app && app->viewport && key != SIZE_MINIMIZED)
            app->layout(LOWORD(data), HIWORD(data));
        return 0;
    case WM_COMMAND:
        if (LOWORD(key) == IDCANCEL) {
            PostQuitMessage(0);
            return 0;
        }
        if (app)
            app->command(LOWORD(key), HIWORD(key));
        return 0;
    case WM_HSCROLL:
        if (app && data) {
            const auto slider = reinterpret_cast<HWND>(data);
            const int id = GetDlgCtrlID(slider);
            const float value = float(SendMessage(slider, TBM_GETPOS, 0, 0)) / 100.f;
            if (id == lightX)
                app->state.light.x = value;
            if (id == lightY)
                app->state.light.y = value;
            if (id == lightZ)
                app->state.light.z = value;
            if (id == brightness)
                app->state.brightness = value;
            app->syncSliders();
            app->dirty = true;
        }
        return 0;
    }
    return DefWindowProc(window, message, key, data);
}

void advanceCamera(App &app, float dt) {
    if (GetFocus() != app.viewport || GetForegroundWindow() != app.window)
        return;
    const auto held = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
    const int longitudinal = (held('W') || held(VK_UP)) - (held('S') || held(VK_DOWN));
    const int lateral = (held('D') || held(VK_RIGHT)) - (held('A') || held(VK_LEFT));
    const int vertical = held('E') - held('Q');
    if (!longitudinal && !lateral && !vertical)
        return;
    auto &camera = app.state.camera;
    camera.move((camera.forward() * float(longitudinal) + camera.right() * float(lateral) +
                 Vec{0, float(vertical), 0}) *
                (3.1f * dt));
    app.dirty = true;
}

void selfTest(Renderer &renderer, App &app) {
    const auto sample = [&] {
        renderer.draw(app.state, 480, 360, false);
        auto hash = renderer.checksum();
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("OpenGL reported an error while rendering.");
        return hash;
    };
    unsigned previous = sample();
    const auto changed = [&](const char *name) {
        const auto current = sample();
        if (current == previous)
            throw std::runtime_error(std::string(name) + " did not change the frame.");
        previous = current;
    };
    SendMessage(app.window, WM_COMMAND, camera2, 0);
    changed("Camera preset");
    SendMessage(app.viewport, WM_MOUSEWHEEL, MAKEWPARAM(0, 120), 0);
    changed("Mouse wheel");
    SendMessage(app.sliders[0], TBM_SETPOS, TRUE, 200);
    SendMessage(app.window, WM_HSCROLL, TB_THUMBPOSITION, reinterpret_cast<LPARAM>(app.sliders[0]));
    changed("Light movement");
    CheckDlgButton(app.window, caustics, BST_UNCHECKED);
    SendMessage(app.window, WM_COMMAND, caustics, 0);
    changed("Floor caustics");
    CheckDlgButton(app.window, dispersion, BST_UNCHECKED);
    SendMessage(app.window, WM_COMMAND, dispersion, 0);
    changed("Glass dispersion");
    SendMessage(app.window, WM_COMMAND, resetLight, 0);
    if (app.state.light.x != State{}.light.x)
        throw std::runtime_error("Light reset did not restore its position.");
    changed("Light reset");
}

void run(HINSTANCE instance, int show, bool verify) {
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_BAR_CLASSES};
    InitCommonControlsEx(&common);
    App app;
    WNDCLASS mainClass{};
    mainClass.hInstance = instance;
    mainClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    mainClass.hbrBackground = GetSysColorBrush(COLOR_3DFACE);
    mainClass.lpfnWndProc = mainEvents;
    mainClass.lpszClassName = L"CausticsLab";
    WNDCLASS viewClass{};
    viewClass.style = CS_OWNDC;
    viewClass.hInstance = instance;
    viewClass.hCursor = LoadCursor(nullptr, IDC_CROSS);
    viewClass.lpfnWndProc = viewportEvents;
    viewClass.lpszClassName = L"CausticsViewport";
    if (!RegisterClass(&mainClass) || !RegisterClass(&viewClass)) {
        throw std::runtime_error("Could not register the Caustics window.");
    }

    RECT desktop{};
    SystemParametersInfo(SPI_GETWORKAREA, 0, &desktop, 0);
    app.window = CreateWindow(
        mainClass.lpszClassName, L"Caustics | Optics Lab", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, std::min(1320, int(desktop.right - desktop.left)),
        std::min(850, int(desktop.bottom - desktop.top)), nullptr, nullptr, instance, &app);
    if (!app.window)
        throw std::runtime_error("Could not create the Caustics window.");
    RECT bounds{};
    GetClientRect(app.window, &bounds);
    const int width = std::max(1, int(bounds.right) - sidebarWidth);
    app.viewport = CreateWindow(viewClass.lpszClassName, L"",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, 0, 0, width,
                                bounds.bottom, app.window, nullptr, instance, &app);
    if (!app.viewport)
        throw std::runtime_error("Could not create the OpenGL viewport.");
    app.controls(width);

    {
        Renderer renderer(app.viewport);
        renderer.initialize();
        if (verify) {
            selfTest(renderer, app);
        } else {
            ShowWindow(app.window, show);
            SetFocus(app.viewport);
            using Clock = std::chrono::steady_clock;
            auto last = Clock::now();
            bool running = true;
            while (running) {
                MSG message{};
                while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
                    if (message.message == WM_QUIT) {
                        running = false;
                        break;
                    }
                    if (!IsDialogMessage(app.window, &message)) {
                        TranslateMessage(&message);
                        DispatchMessage(&message);
                    }
                }
                if (!running)
                    break;
                if (IsIconic(app.window)) {
                    WaitMessage();
                    last = Clock::now();
                    continue;
                }
                const auto now = Clock::now();
                advanceCamera(app,
                              std::min(.05f, std::chrono::duration<float>(now - last).count()));
                last = now;
                if (app.dirty) {
                    GetClientRect(app.viewport, &bounds);
                    if (bounds.right > 0 && bounds.bottom > 0)
                        renderer.draw(app.state, bounds.right, bounds.bottom);
                    app.dirty = false;
                }
                MsgWaitForMultipleObjects(0, nullptr, FALSE, 12, QS_ALLINPUT);
            }
        }
    }
    DestroyWindow(app.window);
}

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int show) {
    const bool verify = std::wstring(args) == L"--self-test";
    try {
        run(instance, show, verify);
        return 0;
    } catch (const std::exception &error) {
        if (verify) {
            if (FILE *stream = nullptr; fopen_s(&stream, "caustics-self-test.log", "w") == 0) {
                std::fputs(error.what(), stream);
                std::fclose(stream);
            }
        } else {
            MessageBoxA(nullptr, error.what(), "Caustics - OpenGL 3.3 required",
                        MB_OK | MB_ICONERROR);
        }
        return 1;
    }
}
