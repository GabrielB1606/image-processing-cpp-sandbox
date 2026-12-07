#pragma once

#include "image.hpp"

class ImageFilter {
public:
    static bool apply(Image& image, ImageFilterType filter);
    static const char* name(ImageFilterType filter);

private:
    static void grayscale(Image& image);
    static void reverse(Image& image);
};
