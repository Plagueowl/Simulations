#include "renderer.h"
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <iterator>
#include <utility>
#include <stdexcept>
#include <string>

namespace {
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
constexpr int headerHeight = 88;
constexpr int footerHeight = 60;
constexpr unsigned exportWidth = 3840, exportHeight = 2160;
constexpr std::array<unsigned, 3> previewWidths{960, 1280, 1920};

void winCheck(HRESULT status, const char *operation) {
    if (SUCCEEDED(status))
        return;
    char description[160]{};
    std::snprintf(description, sizeof(description), "%s failed (0x%08lX).", operation,
                  static_cast<unsigned long>(status));
    throw std::runtime_error(description);
}
struct ComApartment {
    ComApartment() {
        winCheck(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM initialization");
    }
    ~ComApartment() {
        CoUninitialize();
    }
};
struct Font {
    HFONT handle = nullptr;
    Font(int height, int weight)
        : handle(CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, L"Segoe UI")) {}
    ~Font() {
        if (handle)
            DeleteObject(handle);
    }
};

void savePng(const std::filesystem::path &path, const Renderer &renderer) {
    const auto &stats = renderer.stats();
    const UINT stride = stats.width * 4;

    ComPtr<IWICImagingFactory> factory;
    winCheck(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(factory.GetAddressOf())),
             "WIC factory");
    ComPtr<IWICStream> stream;
    winCheck(factory->CreateStream(stream.GetAddressOf()), "PNG stream creation");
    winCheck(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE), "Opening PNG output");
    ComPtr<IWICBitmapEncoder> encoder;
    winCheck(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf()),
             "PNG encoder creation");
    winCheck(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache),
             "PNG encoder initialization");
    ComPtr<IWICBitmapFrameEncode> frame;
    winCheck(encoder->CreateNewFrame(frame.GetAddressOf(), nullptr), "PNG frame creation");
    winCheck(frame->Initialize(nullptr), "PNG frame initialization");
    winCheck(frame->SetSize(stats.width, stats.height), "PNG dimensions");
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    winCheck(frame->SetPixelFormat(&format), "PNG pixel format");
    if (!IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA))
        throw std::runtime_error("The PNG encoder did not accept BGRA.");

    auto *bytes = reinterpret_cast<const BYTE *>(renderer.pixels().data());
    winCheck(
        frame->WritePixels(stats.height, stride, stride * stats.height, const_cast<BYTE *>(bytes)),
        "PNG pixels");
    winCheck(frame->Commit(), "PNG frame commit");
    winCheck(encoder->Commit(), "PNG file commit");
}

std::filesystem::path executablePath() {
    std::wstring path(32768, L'\0');
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!count || count >= path.size())
        throw std::runtime_error("Cannot locate the executable.");
    path.resize(count);
    return path;
}
std::wstring wide(const char *message) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, message, -1, nullptr, 0);
    if (!size)
        return L"Unknown error";
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, message, -1, result.data(), size);
    result.pop_back();
    return result;
}
void fill(HDC dc, const RECT &rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}
void label(HDC dc, int x, int y, const std::wstring &value, COLORREF color, HFONT font) {
    const auto previous = SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    TextOutW(dc, x, y, value.c_str(), static_cast<int>(value.size()));
    if (previous)
        SelectObject(dc, previous);
}

struct App {
    Renderer renderer;
    HWND window = nullptr;
    int exitCode = 0;
    View view;
    Font titleFont{29, FW_SEMIBOLD}, bodyFont{16, FW_NORMAL}, strongFont{16, FW_SEMIBOLD};
    unsigned quality = 1, exportSamples = 128;
    bool exporting = false, paused = false, dragging = false, refresh = true;
    int mouseX = 0, mouseY = 0;
    float fps = 0;
    Clock::time_point lastFrame{}, lastMemory{};
    std::filesystem::path output;
    std::wstring notice;

    explicit App(const std::filesystem::path &ptx) : renderer(ptx) {
        previewSize();
    }
    void previewSize() {
        const unsigned width = previewWidths[quality];
        renderer.resize(width, width * 9 / 16);
        refresh = true;
        lastFrame = {};
    }
    void reset() {
        renderer.reset();
        refresh = true;
    }
    void beginExport() {
        wchar_t filename[32768] = L"path-trace-4k.png";
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = window;
        dialog.lpstrFilter = L"PNG image (*.png)\0*.png\0";
        dialog.lpstrFile = filename;
        dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
        dialog.lpstrDefExt = L"png";
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&dialog))
            return;
        output = filename;
        renderer.resize(exportWidth, exportHeight);
        notice = L"Rendering 4K PNG. Esc cancels.";
        exporting = true;
        lastFrame = {};
    }
    void endExport(std::wstring message) {
        exporting = false;
        notice = std::move(message);
        previewSize();
    }
    bool frame() {
        const bool takeSample = exporting || !paused || renderer.stats().samples == 0;
        if (!takeSample && !refresh)
            return false;
        if (takeSample)
            renderer.render(view);
        const unsigned spp = renderer.stats().samples;
        if (exporting && spp >= exportSamples) {
            try {
                renderer.present(view, true);
                savePng(output, renderer);
                endExport(L"Saved " + output.filename().wstring());
            } catch (const std::exception &error) {
                endExport(L"Export failed");
                MessageBoxW(window, wide(error.what()).c_str(), L"PNG export",
                            MB_OK | MB_ICONERROR);
            }
        } else if (!exporting || spp == 1 || spp % 8 == 0) {
            renderer.present(view, !exporting && spp >= 4);
            const auto now = Clock::now();
            if (!exporting && lastFrame != Clock::time_point{}) {
                const float interval = std::chrono::duration<float>(now - lastFrame).count();
                const float instantaneous = 1.f / std::max(0.0001f, interval);
                fps = fps > 0 ? fps * .88f + instantaneous * .12f : instantaneous;
            }
            lastFrame = now;
        }
        const auto now = Clock::now();
        if (now - lastMemory >= std::chrono::seconds(1)) {
            renderer.readMemory();
            lastMemory = now;
        }
        refresh = false;
        InvalidateRect(window, nullptr, FALSE);
        UpdateWindow(window);
        return true;
    }
    void key(WPARAM code) {
        if (exporting) {
            if (code == VK_ESCAPE)
                endExport(L"Export canceled");
            return;
        }
        switch (code) {
        case 'P':
            beginExport();
            break;
        case 'D':
            view.denoise = !view.denoise;
            refresh = true;
            break;
        case 'R':
            view = View{};
            reset();
            break;
        case 'V':
            quality = (quality + 1) % static_cast<unsigned>(previewWidths.size());
            previewSize();
            break;
        case 'B':
            view.bounces = view.bounces == 16 ? 1 : view.bounces + 1;
            reset();
            break;
        case 'U':
            exportSamples = exportSamples == 512 ? 32 : exportSamples * 2;
            break;
        case 'A':
            view.aperture = view.aperture >= .079f ? 0 : view.aperture + .02f;
            reset();
            break;
        case VK_OEM_4:
            view.focus = std::max(1.f, view.focus - .25f);
            reset();
            break;
        case VK_OEM_6:
            view.focus = std::min(20.f, view.focus + .25f);
            reset();
            break;
        case VK_OEM_MINUS:
        case VK_SUBTRACT:
            view.exposure = std::max(-6.f, view.exposure - .25f);
            refresh = true;
            break;
        case VK_OEM_PLUS:
        case VK_ADD:
            view.exposure = std::min(6.f, view.exposure + .25f);
            refresh = true;
            break;
        case VK_SPACE:
            paused = !paused;
            lastFrame = {};
            fps = 0;
            break;
        case VK_ESCAPE:
            DestroyWindow(window);
            break;
        default:
            return;
        }
        InvalidateRect(window, nullptr, FALSE);
    }
    void paint(HDC target, const RECT &bounds) const {
        if (bounds.right <= 0 || bounds.bottom <= 0)
            return;
        HDC buffer = CreateCompatibleDC(target);
        HBITMAP canvas =
            buffer ? CreateCompatibleBitmap(target, bounds.right, bounds.bottom) : nullptr;
        const bool offscreen = canvas != nullptr;
        HGDIOBJ previous = offscreen ? SelectObject(buffer, canvas) : nullptr;
        HDC dc = offscreen ? buffer : target;
        constexpr auto bg = RGB(17, 20, 25), dim = RGB(163, 174, 190), ink = RGB(233, 241, 250);
        constexpr auto accent = RGB(123, 218, 191);
        fill(dc, bounds, bg);
        fill(dc, {0, headerHeight - 1, bounds.right, headerHeight}, RGB(54, 66, 78));
        label(dc, 21, 8, L"OptiX Path Tracer", ink, titleFont.handle);
        const auto &s = renderer.stats();
        const double gib = 1024.0 * 1024 * 1024;
        const auto used = s.totalVram >= s.freeVram ? s.totalVram - s.freeVram : 0;
        wchar_t line[300]{};
        wchar_t rate[48]{};
        if (exporting)
            swprintf_s(rate, L"Export %u / %u spp", s.samples, exportSamples);
        else if (paused)
            swprintf_s(rate, L"Paused");
        else
            swprintf_s(rate, L"%.1f FPS", fps);
        swprintf_s(
            line,
            L"%ls     %u x %u     %u spp     %.2f ms/sample GPU     CUDA VRAM %.2f / %.2f GiB",
            rate, s.width, s.height, s.samples, s.gpuMs, used / gib, s.totalVram / gib);
        label(dc, 22, 45, line, accent, strongFont.handle);
        const wchar_t *denoise = view.denoise ? (s.denoised ? L"Active" : L"On") : L"Off";
        swprintf_s(line,
                   L"%u bounces     Aperture %.2f     Focus %.2f     Exposure %+.2f EV     "
                   L"Denoiser %ls     4K %u spp",
                   view.bounces, view.aperture, view.focus, view.exposure, denoise, exportSamples);
        label(dc, 22, 65, line, dim, bodyFont.handle);
        const int spaceW = std::max(0L, bounds.right - 40);
        const int spaceH = std::max(0L, bounds.bottom - headerHeight - footerHeight - 12);
        const int w = std::min(spaceW, spaceH * 16 / 9), h = w * 9 / 16;
        if (w > 0 && h > 0) {
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = static_cast<LONG>(s.width);
            info.bmiHeader.biHeight = -static_cast<LONG>(s.height);
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(dc, COLORONCOLOR);
            StretchDIBits(dc, (bounds.right - w) / 2, headerHeight + (spaceH - h) / 2, w, h, 0, 0,
                          s.width, s.height, renderer.pixels().data(), &info, DIB_RGB_COLORS,
                          SRCCOPY);
        }
        const int footer = bounds.bottom - footerHeight;
        label(dc, 22, footer,
              L"Drag orbit   Wheel dolly   Space pause   R reset   V resolution   B bounces   D "
              L"denoise   A aperture",
              dim, bodyFont.handle);
        label(dc, 22, footer + 19,
              L"[ / ] focus   - / + exposure   U export samples   P export 4K   Esc cancel or exit",
              dim, bodyFont.handle);
        if (!notice.empty())
            label(dc, 22, footer + 38, notice, accent, strongFont.handle);
        if (offscreen) {
            BitBlt(target, 0, 0, bounds.right, bounds.bottom, buffer, 0, 0, SRCCOPY);
            SelectObject(buffer, previous);
            DeleteObject(canvas);
        }
        if (buffer)
            DeleteDC(buffer);
    }
};

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_NCCREATE) {
        const auto *cs = reinterpret_cast<const CREATESTRUCTW *>(l);
        auto *app = static_cast<App *>(cs->lpCreateParams);
        app->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    auto *app = reinterpret_cast<App *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!app)
        return DefWindowProcW(window, message, w, l);
    try {
        switch (message) {
        case WM_GETMINMAXINFO: {
            auto *info = reinterpret_cast<MINMAXINFO *>(l);
            info->ptMinTrackSize = {820, 500};
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            RECT bounds{};
            const HDC dc = BeginPaint(window, &paint);
            GetClientRect(window, &bounds);
            app->paint(dc, bounds);
            EndPaint(window, &paint);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_KEYDOWN:
            if (!(l & (1L << 30)))
                app->key(w);
            return 0;
        case WM_LBUTTONDOWN:
            if (!app->exporting) {
                app->mouseX = static_cast<short>(LOWORD(l));
                app->mouseY = static_cast<short>(HIWORD(l));
                app->dragging = true;
                SetCapture(window);
            }
            return 0;
        case WM_LBUTTONUP:
            if (app->dragging)
                ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
            app->dragging = false;
            return 0;
        case WM_MOUSEMOVE:
            if (app->dragging && !app->exporting) {
                const int x = static_cast<short>(LOWORD(l)), y = static_cast<short>(HIWORD(l));
                if (x != app->mouseX || y != app->mouseY) {
                    app->view.yaw =
                        std::clamp(app->view.yaw - .004f * (x - app->mouseX), -.28f, .28f);
                    app->view.pitch =
                        std::clamp(app->view.pitch + .004f * (y - app->mouseY), -.18f, .28f);
                    app->mouseX = x;
                    app->mouseY = y;
                    app->reset();
                }
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (!app->exporting) {
                const float clicks = float(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA;
                app->view.distance =
                    std::clamp(app->view.distance * std::pow(.92f, clicks), 4.3f, 11.f);
                app->reset();
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(app->exitCode);
            return 0;
        }
    } catch (const std::exception &error) {
        app->exitCode = 1;
        MessageBoxW(window, wide(error.what()).c_str(), L"OptiX Path Tracer", MB_OK | MB_ICONERROR);
        DestroyWindow(window);
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

int runPreview(HINSTANCE instance, int show, const std::filesystem::path &ptx) {
    App app(ptx);
    WNDCLASSW type{};
    type.lpfnWndProc = windowProc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpszClassName = L"OptixPathTracer";
    if (!RegisterClassW(&type))
        throw std::runtime_error("Cannot register the preview window.");
    HWND window =
        CreateWindowExW(0, type.lpszClassName, L"OptiX Path Tracer", WS_OVERLAPPEDWINDOW,
                        CW_USEDEFAULT, CW_USEDEFAULT, 1260, 860, nullptr, nullptr, instance, &app);
    if (!window)
        throw std::runtime_error("Cannot open the preview window.");
    ShowWindow(window, show);
    MSG message{};
    for (;;) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return static_cast<int>(message.wParam);
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if ((!app.exporting && IsIconic(window)) || !app.frame())
            WaitMessage();
    }
}

int runHeadless(const std::filesystem::path &ptx, int argc, wchar_t **argv) {
    if (argc < 4 || argc > 5 || std::wcscmp(argv[1], L"--export") != 0)
        throw std::invalid_argument("Usage: OptixPathTracer --export output.png samples [--raw]");
    if (argc == 5 && std::wcscmp(argv[4], L"--raw") != 0)
        throw std::invalid_argument("The optional export argument is --raw.");
    wchar_t *end = nullptr;
    const unsigned long samples = std::wcstoul(argv[3], &end, 10);
    if (end == argv[3] || *end || samples < 1 || samples > 4096)
        throw std::invalid_argument("Sample count must be between 1 and 4096.");
    const std::filesystem::path path = argv[2];
    Renderer renderer(ptx);
    View view;
    view.denoise = argc == 4;
    renderer.resize(exportWidth, exportHeight);
    for (unsigned i = 0; i < samples; ++i)
        renderer.render(view);
    renderer.present(view, true);
    savePng(path, renderer);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    int argc = 0;
    std::unique_ptr<wchar_t *, decltype(&LocalFree)> argv(
        CommandLineToArgvW(GetCommandLineW(), &argc), &LocalFree);
    const bool headless = argc > 1;
    try {
        if (!argv)
            throw std::runtime_error("Cannot parse the command line.");
        ComApartment com;
        const auto ptx = executablePath().parent_path() / L"path_tracer.ptx";
        return headless ? runHeadless(ptx, argc, argv.get()) : runPreview(instance, show, ptx);
    } catch (const std::exception &error) {
        if (headless) {
            const std::string message = std::string(error.what()) + "\r\n";
            const HANDLE output = GetStdHandle(STD_ERROR_HANDLE);
            DWORD written = 0;
            if (output && output != INVALID_HANDLE_VALUE)
                WriteFile(output, message.data(), static_cast<DWORD>(message.size()), &written,
                          nullptr);
        } else {
            MessageBoxW(nullptr, wide(error.what()).c_str(), L"OptiX Path Tracer",
                        MB_OK | MB_ICONERROR);
        }
        return 1;
    }
}
