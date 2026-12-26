#pragma once

#include "image.hpp"
#include "image_pipeline.hpp"

#include <cstddef>

void draw_ui(Image& image, bool& showDemo, char* outputPath, std::size_t outputPathSize,
             ImagePipeline &pipeline);
