#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <chrono>
#include <cmath>

struct State {
    double angle = 1.05;
    double velocity = 0.0;
};
struct App {
    State state;
    bool paused = false;
    bool resetClock = false;
};

void advance(State &state, double dt) {
    constexpr double gravity = 9.81;
    constexpr double length = 1.5;
    state.velocity -= (gravity / length) * std::sin(state.angle) * dt;
    state.angle += state.velocity * dt;
}

void disk(double x, double y, double radius) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2d(x, y);
    for (int i = 0; i <= 64; ++i) {
        const double a = 6.283185307179586 * i / 64;
        glVertex2d(x + radius * std::cos(a), y + radius * std::sin(a));
    }
    glEnd();
}

void draw(const State &state, int width, int height) {
    const double aspect = double(width) / height;
    const double halfWidth = std::max(1.0, aspect);
    const double halfHeight = halfWidth / aspect;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glClearColor(.045f, .075f, .095f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    constexpr double pivotY = .56, arm = 1.12;
    const double x = arm * std::sin(state.angle);
    const double y = pivotY - arm * std::cos(state.angle);
    glColor3f(.50f, .75f, .73f);
    glBegin(GL_LINES);
    glVertex2d(0, pivotY);
    glVertex2d(x, y);
    glEnd();
    disk(0, pivotY, .028);
    glColor3f(.99f, .67f, .33f);
    disk(x, y, .085);
}

LRESULT CALLBACK events(HWND window, UINT message, WPARAM key, LPARAM data) {
    if (message == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCT *>(data);
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto app = reinterpret_cast<App *>(GetWindowLongPtr(window, GWLP_USERDATA));
    if (message == WM_KEYDOWN && app) {
        if (data & (1L << 30))
            return 0;
        if (key == VK_SPACE) {
            app->paused = !app->paused;
            app->resetClock = true;
        }
        if (key == 'R') {
            app->state = State{};
            app->resetClock = true;
        }
        if (key == VK_ESCAPE)
            PostMessage(window, WM_CLOSE, 0, 0);
        return 0;
    }
    if (message == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(window, message, key, data);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    App app;
    WNDCLASS cls{};
    cls.style = CS_OWNDC;
    cls.lpfnWndProc = events;
    cls.hInstance = instance;
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    cls.lpszClassName = L"SimulationStarter";
    if (!RegisterClass(&cls))
        return 1;
    HWND window = CreateWindow(
        cls.lpszClassName, L"Pendulum   |   Space pause   R reset   Esc close", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 900, 620, nullptr, nullptr, instance, &app);
    if (!window)
        return 1;
    HDC dc = GetDC(window);
    PIXELFORMATDESCRIPTOR format{};
    format.nSize = sizeof(format);
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    int index = ChoosePixelFormat(dc, &format);
    HGLRC context = nullptr;
    if (index && SetPixelFormat(dc, index, &format))
        context = wglCreateContext(dc);
    if (!context || !wglMakeCurrent(dc, context)) {
        MessageBox(window, L"Could not initialize OpenGL.", L"Simulation starter", MB_ICONERROR);
        return 1;
    }
    ShowWindow(window, show);
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    constexpr double step = 1.0 / 240.0;
    double accumulator = 0;
    bool running = true;
    while (running) {
        MSG msg{};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running)
            break;
        RECT rect{};
        GetClientRect(window, &rect);
        if (IsIconic(window) || !rect.right || !rect.bottom) {
            WaitMessage();
            app.resetClock = true;
            continue;
        }
        auto now = Clock::now();
        if (app.resetClock) {
            accumulator = 0;
            last = now;
            app.resetClock = false;
        }
        if (!app.paused)
            accumulator += std::min(.1, std::chrono::duration<double>(now - last).count());
        last = now;
        while (accumulator >= step) {
            advance(app.state, step);
            accumulator -= step;
        }
        draw(app.state, rect.right, rect.bottom);
        SwapBuffers(dc);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 12, QS_ALLINPUT);
    }
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(context);
    ReleaseDC(window, dc);
    DestroyWindow(window);
    return 0;
}
