#include "image_filter.hpp"

bool ImageFilter::apply_cpu(std::vector<std::uint8_t> &pixels,
                            ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::CpuGrayscale:
        grayscale(pixels);
        return true;
    case ImageFilterType::CpuReverse:
        reverse(pixels);
        return true;
    case ImageFilterType::GpuGrayscale:
    case ImageFilterType::GpuReverse:
        return false;
    }
    return false;
}

bool ImageFilter::is_gpu(ImageFilterType filter) {
    return filter == ImageFilterType::GpuGrayscale ||
           filter == ImageFilterType::GpuReverse;
}

bool ImageFilter::is_valid(ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::CpuGrayscale:
    case ImageFilterType::CpuReverse:
    case ImageFilterType::GpuGrayscale:
    case ImageFilterType::GpuReverse:
        return true;
    }
    return false;
}

const char* ImageFilter::name(ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::CpuGrayscale:
        return "Grayscale";
    case ImageFilterType::CpuReverse:
        return "Reverse";
    case ImageFilterType::GpuGrayscale:
        return "GPU Grayscale";
    case ImageFilterType::GpuReverse:
        return "GPU Reverse";
    }
    return "Unknown filter";
}

void ImageFilter::grayscale(std::vector<std::uint8_t> &pixels) {
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        const unsigned int gray =
            (299u * pixels[i] + 587u * pixels[i + 1] +
             114u * pixels[i + 2] + 500u) /
            1000u;
        pixels[i] = static_cast<std::uint8_t>(gray);
        pixels[i + 1] = static_cast<std::uint8_t>(gray);
        pixels[i + 2] = static_cast<std::uint8_t>(gray);
    }
}

void ImageFilter::reverse(std::vector<std::uint8_t> &pixels) {
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        pixels[i] = static_cast<std::uint8_t>(255u - pixels[i]);
        pixels[i + 1] = static_cast<std::uint8_t>(255u - pixels[i + 1]);
        pixels[i + 2] = static_cast<std::uint8_t>(255u - pixels[i + 2]);
    }
}
