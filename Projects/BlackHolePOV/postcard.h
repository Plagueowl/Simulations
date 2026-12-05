#pragma once
bool takePhoto = false;
void savePostcard(int width, int height, const std::filesystem::path &directory) {
    std::vector<unsigned char> rgb(size_t(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    const unsigned stride = (3 * width + 3) & ~3u;
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER info{};
    file.bfType = 0x4d42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + stride * height;
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = height;
    info.biPlanes = 1;
    info.biBitCount = 24;
    std::filesystem::create_directories(directory);
    auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
    std::ofstream output(directory / (std::to_string(stamp) + ".bmp"), std::ios::binary);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(reinterpret_cast<char *>(&file), sizeof(file));
    output.write(reinterpret_cast<char *>(&info), sizeof(info));
    std::vector<unsigned char> row(stride);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            size_t i = 3 * (size_t(y) * width + x);
            row[3 * x] = rgb[i + 2];
            row[3 * x + 1] = rgb[i + 1];
            row[3 * x + 2] = rgb[i];
        }
        output.write(reinterpret_cast<char *>(row.data()), stride);
    }
}
