#pragma once

#include "image.hpp"

#include <cstddef>

void draw_ui(Image& image, bool& showDemo, char* outputPath, std::size_t outputPathSize,
             unsigned int texture);
