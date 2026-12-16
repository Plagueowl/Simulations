#pragma once
struct FlashPoint {
    float x, y, z, t;
};
struct FlashRay {
    unsigned order;
    std::vector<FlashPoint> points;
};
struct FlashView {
    bool active = false, dirty = false;
    float clock = 0, angle = .75f, tilt = .83f, zoom = 1, duration = 0;
    unsigned n = 0, bins = 0;
    std::vector<unsigned char> images;
    std::vector<FlashRay> rays;
    void enter() {
        active = true;
        dirty = true;
        clock = 0;
    }

    static fs::path findPython(fs::path folder) {
        wchar_t path[32768]{};
        const auto length = GetEnvironmentVariableW(L"SIMULATION_TOOLS", path, 32768);
        if (length && length < 32768) {
            auto python = fs::path(path) / L"python/python.exe";
            if (fs::is_regular_file(python)) return python;
        }
        for (;;) {
            for (const auto &tools : {folder / L"Tools", folder / L"Simulations/Tools"}) {
                const auto python = tools / L"python/python.exe";
                if (fs::is_regular_file(python)) return python;
            }
            if (folder == folder.root_path()) break;
            folder = folder.parent_path();
        }
        const auto found = SearchPathW(nullptr, L"python.exe", nullptr, 32768, path, nullptr);
        if (found && found < 32768) return path;
        throw std::runtime_error("Set SIMULATION_TOOLS to your Tools folder or add Python to PATH.");
    }

    void load(const fs::path &build) {
        const auto root = build.parent_path();
        const auto python = findPython(root);
        wchar_t tempDir[MAX_PATH]{}, file[MAX_PATH]{};
        if (!GetTempPathW(MAX_PATH, tempDir) || !GetTempFileNameW(tempDir, L"bhp", 0, file))
            throw std::runtime_error("Cannot create temporary flash buffer");
        struct Cleanup {
            const wchar_t *file;
            ~Cleanup() { DeleteFileW(file); }
        } cleanup{file};
        double r = 2. * distanceToHole, inc = 1.5707963267948966 - pitch,
               az = 1.5707963267948966 - yaw;
        std::wstring command = L"\"" + python.wstring() + L"\" \"" +
                               (root / L"kerr/trace.py").wstring() + L"\" " + std::to_wstring(r) +
                               L" " + std::to_wstring(inc) + L" " + std::to_wstring(az) + L" \"" +
                               file + L"\" " + std::to_wstring(spinPercent / 100.);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            throw std::runtime_error("Could not launch shared GPU tools for the Kerr view");
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (code)
            throw std::runtime_error("GPU flash tracing failed. Check the NVIDIA driver and "
                                     "rebuild the Kerr PTX using Build.cmd.");
        std::ifstream in(fs::path(file), std::ios::binary);
        auto word = [&]() {
            unsigned v = 0;
            in.read(reinterpret_cast<char *>(&v), 4);
            return v;
        };
        n = word();
        bins = word();
        unsigned count = word();
        if (n != 192 || !bins || bins > 240 || count > 12)
            throw std::runtime_error("Invalid flash buffer");
        rays.clear();
        duration = 0;
        for (unsigned j = 0; j < count; ++j) {
            FlashRay ray;
            ray.order = word();
            unsigned length = word();
            if (ray.order > 2 || length < 2 || length > 4502)
                throw std::runtime_error("Invalid Kerr ray");
            ray.points.resize(length);
            in.read(reinterpret_cast<char *>(ray.points.data()), length * sizeof(FlashPoint));
            duration = std::max(duration, ray.points.back().t);
            rays.push_back(std::move(ray));
        }
        images.resize(size_t(n) * n * bins);
        in.read(reinterpret_cast<char *>(images.data()), images.size());
        if (!in)
            throw std::runtime_error("Incomplete flash buffer");
        duration = std::max(duration + 5, 20.f);
        dirty = false;
    }

    void draw(int w, int h) {
        glClearColor(.035f, .065f, .08f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, w, h, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        float cx = w * .33f, cy = h * .51f, scale = std::min(w * .025f, h * .032f) * zoom;
        auto projectPoint = [&](FlashPoint p) {
            float horizontal = p.x * cosf(angle) - p.y * sinf(angle);
            float depth = p.x * sinf(angle) + p.y * cosf(angle);
            return Pixel{cx + scale * horizontal,
                         cy + scale * (depth * sinf(tilt) - p.z * cosf(tilt))};
        };
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, int(.64 * w), h);
        glColor3f(.01f, .013f, .015f);
        ring(cx, cy, scale * (1.f + sqrtf(1.f - spinPercent * spinPercent * .0001f)), true);
        glColor3f(.45f, .5f, .56f);
        ring(cx, cy, scale * (1.f + sqrtf(1.f - spinPercent * spinPercent * .0001f)));
        constexpr float colors[][3] = {{.4f, .96f, .80f}, {1.f, .63f, .36f}, {.68f, .62f, 1.f}};
        for (const auto &ray : rays) {
            const auto &points = ray.points;
            const auto &c = colors[ray.order];
            glColor3f(.48f * c[0], .48f * c[1], .48f * c[2]);
            glBegin(GL_LINE_STRIP);
            for (auto p : points) {
                auto q = projectPoint(p);
                glVertex2f(q.x, q.y);
            }
            glEnd();
            float backward = points.back().t - clock;
            if (backward < 0)
                continue;
            auto b = std::lower_bound(points.begin() + 1, points.end(), backward,
                                      [](const FlashPoint &p, float t) { return p.t < t; });
            const auto &a = *(b - 1);
            float s = std::clamp((backward - a.t) / std::max(1.e-8f, b->t - a.t), 0.f, 1.f);
            auto q = projectPoint(
                {a.x + s * (b->x - a.x), a.y + s * (b->y - a.y), a.z + s * (b->z - a.z), backward});
            glColor3fv(c);
            ring(q.x, q.y, 4, true);
        }
        glDisable(GL_SCISSOR_TEST);
        unsigned k = std::min(bins - 1, unsigned(clock));
        float side = std::min(w * .32f, h * .60f), x = w * .66f, y = (h - side) * .5f;
        glRasterPos2f(x, y);
        glPixelZoom(side / n, -side / n);
        glDrawPixels(n, n, GL_LUMINANCE, GL_UNSIGNED_BYTE, images.data() + size_t(k) * n * n);
        glPixelZoom(1, 1);
        glColor3f(.85f, .93f, .96f);
        label(16, 26, "KERR FLASH  /  photon paths");
        label(x, y - 10, "Arrival image at your POV");
        label(16, h - 43, "Teal: first crossing   Orange: second   Violet: third");
        char text[180];
        std::snprintf(text, sizeof(text),
                      "t = %.1f GM/c^3   |   %zu rays   |   Space pause   Arrows scrub   Drag "
                      "rotate   Wheel zoom   K return",
                      clock, rays.size());
        label(16, h - 18, text);
        if (rays.empty())
            label(16, 60, "No sampled flash paths from this position.");
    }
};
FlashView flash;
