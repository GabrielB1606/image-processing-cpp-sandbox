#pragma once

#include "image.hpp"

#include <vector>

class ImageFilter {
public:
    static bool apply_cpu(std::vector<std::uint8_t> &pixels,
                          ImageFilterType filter);
    static bool apply_cpu(std::vector<std::uint8_t> &pixels, int width,
                          int height, ImageFilterType filter);
    static bool is_gpu(ImageFilterType filter);
    static bool is_valid(ImageFilterType filter);
    static const char* name(ImageFilterType filter);

private:
    static void grayscale(std::vector<std::uint8_t> &pixels);
    static void reverse(std::vector<std::uint8_t> &pixels);
};
