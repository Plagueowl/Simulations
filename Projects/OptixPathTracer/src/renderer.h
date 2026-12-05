#pragma once
#include "shared.h"
#include <filesystem>
#include <memory>
#include <vector>

struct View {
    float yaw = 0, pitch = 0, distance = 7.35f;
    float aperture = 0, focus = 7.35f, exposure = 0;
    unsigned bounces = 8;
    bool denoise = true;
};
struct RenderStats {
    unsigned width = 0, height = 0, samples = 0;
    float gpuMs = 0;
    std::size_t freeVram = 0, totalVram = 0;
    bool denoised = false;
};
class Renderer {
  public:
    explicit Renderer(const std::filesystem::path &ptx);
    ~Renderer();
    void resize(unsigned width, unsigned height);
    void reset();
    void render(const View &view);
    void present(const View &view, bool applyDenoiser);
    void readMemory();
    const RenderStats &stats() const;
    const std::vector<unsigned> &pixels() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
