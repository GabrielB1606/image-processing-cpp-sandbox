#pragma once

#include "image.hpp"

#include <cstdint>
#include <vector>

class OpenCvFilter {
public:
    static bool apply(std::vector<std::uint8_t> &pixels, int width, int height,
                      ImageFilterType filter);
    static bool is_opencv(ImageFilterType filter);
    static const char *name(ImageFilterType filter);
};
