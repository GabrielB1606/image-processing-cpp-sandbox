#include "image_filter.hpp"

bool ImageFilter::apply(Image& image, ImageFilterType filter) {
    if (!image.loaded()) {
        return false;
    }

    switch (filter) {
    case ImageFilterType::Grayscale:
        grayscale(image);
        return true;
    case ImageFilterType::Reverse:
        reverse(image);
        return true;
    }
    return false;
}

const char* ImageFilter::name(ImageFilterType filter) {
    switch (filter) {
    case ImageFilterType::Grayscale:
        return "Grayscale";
    case ImageFilterType::Reverse:
        return "Reverse";
    }
    return "Unknown filter";
}

void ImageFilter::grayscale(Image& image) {
    for (std::size_t i = 0; i < image.pixels_.size(); i += 4) {
        const unsigned int gray =
            (299u * image.pixels_[i] + 587u * image.pixels_[i + 1] +
             114u * image.pixels_[i + 2] + 500u) /
            1000u;
        image.pixels_[i] = static_cast<std::uint8_t>(gray);
        image.pixels_[i + 1] = static_cast<std::uint8_t>(gray);
        image.pixels_[i + 2] = static_cast<std::uint8_t>(gray);
    }
}

void ImageFilter::reverse(Image& image) {
    for (std::size_t i = 0; i < image.pixels_.size(); i += 4) {
        image.pixels_[i] = static_cast<std::uint8_t>(255u - image.pixels_[i]);
        image.pixels_[i + 1] = static_cast<std::uint8_t>(255u - image.pixels_[i + 1]);
        image.pixels_[i + 2] = static_cast<std::uint8_t>(255u - image.pixels_[i + 2]);
    }
}
