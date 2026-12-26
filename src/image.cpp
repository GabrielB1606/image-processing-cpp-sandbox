#include "image.hpp"
#include "image_filter.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace {

std::filesystem::path path_from_utf8(std::string_view utf8Path) {
    std::u8string path;
    path.reserve(utf8Path.size());
    for (const unsigned char byte : utf8Path) {
        path.push_back(static_cast<char8_t>(byte));
    }
    return std::filesystem::path(path);
}

int read_image_stream(void* user, char* data, int size) {
    auto& stream = *static_cast<std::istream*>(user);
    stream.read(data, static_cast<std::streamsize>(size));
    return static_cast<int>(stream.gcount());
}

void skip_image_stream(void* user, int count) {
    auto& stream = *static_cast<std::istream*>(user);
    stream.clear();
    stream.seekg(count, std::ios::cur);
}

int image_stream_eof(void* user) {
    auto& stream = *static_cast<std::istream*>(user);
    return stream.peek() == std::char_traits<char>::eof();
}

const stbi_io_callbacks imageStreamCallbacks{
    read_image_stream,
    skip_image_stream,
    image_stream_eof,
};

struct PngOutput {
    std::ostream& stream;
    bool ok = true;
};

void write_png_data(void* context, void* data, int size) {
    auto& output = *static_cast<PngOutput*>(context);
    output.stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    if (!output.stream) {
        output.ok = false;
    }
}

} // namespace

bool Image::load(const std::string& utf8Path) {
    std::ifstream file(path_from_utf8(utf8Path), std::ios::binary);
    if (!file) {
        status_ = "Could not open image: " + utf8Path;
        return false;
    }

    int width = 0;
    int height = 0;
    int sourceChannels = 0;
    using StbiPixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;
    StbiPixels decoded(stbi_load_from_callbacks(&imageStreamCallbacks, &file, &width, &height,
                                               &sourceChannels, 4),
                       &stbi_image_free);

    if (!decoded) {
        const char* reason = stbi_failure_reason();
        status_ = "Could not decode image: " +
                  std::string(reason ? reason : "unsupported or invalid image");
        return false;
    }

    if (width <= 0 || height <= 0 || width > std::numeric_limits<int>::max() / 4 ||
        static_cast<std::size_t>(width) >
            std::numeric_limits<std::size_t>::max() / 4 / static_cast<std::size_t>(height)) {
        status_ = "Image dimensions are too large.";
        return false;
    }

    const std::size_t byteCount = static_cast<std::size_t>(width) *
                                  static_cast<std::size_t>(height) * 4;
    try {
        std::vector<std::uint8_t> original(decoded.get(), decoded.get() + byteCount);
        original_.swap(original);
    } catch (const std::bad_alloc&) {
        status_ = "Not enough memory to load this image.";
        return false;
    }

    width_ = width;
    height_ = height;
    filters_.clear();
    source_path_ = utf8Path;
    ++revision_;
    ++source_revision_;
    status_ = "Loaded " + utf8Path;
    return true;
}

bool Image::reset() {
    if (!loaded()) {
        return false;
    }

    filters_.clear();
    ++revision_;
    status_ = "Restored the original image and cleared its filters.";
    return true;
}

bool Image::add_filter(ImageFilterType filter) {
    if (!loaded()) {
        status_ = "Load an image before applying a filter.";
        return false;
    }

    if (!ImageFilter::is_valid(filter)) {
        status_ = "Unknown filter.";
        return false;
    }

    try {
        filters_.push_back(filter);
    } catch (const std::bad_alloc&) {
        status_ = "Not enough memory to add this filter.";
        return false;
    }

    ++revision_;
    status_ = "Applied " + std::string(ImageFilter::name(filter)) + ".";
    return true;
}

bool Image::remove_filter(std::size_t index) {
    if (index >= filters_.size()) {
        return false;
    }

    const std::string removedName = ImageFilter::name(filters_[index]);
    filters_.erase(filters_.begin() + static_cast<std::ptrdiff_t>(index));
    ++revision_;
    status_ = "Removed " + removedName + " and reapplied the filter list.";
    return true;
}

bool Image::move_filter(std::size_t from, std::size_t to) {
    if (from >= filters_.size() || to >= filters_.size()) {
        return false;
    }
    if (from == to) {
        return true;
    }

    if (from < to) {
        std::rotate(filters_.begin() + static_cast<std::ptrdiff_t>(from),
                    filters_.begin() + static_cast<std::ptrdiff_t>(from + 1),
                    filters_.begin() + static_cast<std::ptrdiff_t>(to + 1));
    } else {
        std::rotate(filters_.begin() + static_cast<std::ptrdiff_t>(to),
                    filters_.begin() + static_cast<std::ptrdiff_t>(from),
                    filters_.begin() + static_cast<std::ptrdiff_t>(from + 1));
    }

    ++revision_;
    status_ = "Reordered filters and reapplied the filter list.";
    return true;
}

bool Image::save_png(const std::string& utf8Path,
                     std::span<const std::uint8_t> rgbaPixels) {
    if (!loaded()) {
        status_ = "Load an image before saving.";
        return false;
    }
    if (utf8Path.empty()) {
        status_ = "Enter an output PNG path.";
        return false;
    }
    if (rgbaPixels.size() != original_.size()) {
        status_ = "The processed image has an invalid pixel buffer.";
        return false;
    }

    std::ofstream file(path_from_utf8(utf8Path), std::ios::binary);
    if (!file) {
        status_ = "Could not create output file: " + utf8Path;
        return false;
    }

    PngOutput output{file};
    const int written = stbi_write_png_to_func(
        write_png_data, &output, width_, height_, 4, rgbaPixels.data(), width_ * 4);
    file.flush();
    const bool flushOk = file.good();
    file.close();
    const bool closeOk = !file.fail();
    if (!written || !output.ok || !flushOk || !closeOk) {
        status_ = "Could not write PNG: " + utf8Path;
        return false;
    }

    status_ = "Saved PNG to " + utf8Path;
    return true;
}

bool Image::loaded() const {
    return !original_.empty();
}

int Image::width() const {
    return width_;
}

int Image::height() const {
    return height_;
}

const std::vector<std::uint8_t>& Image::source_pixels() const {
    return original_;
}

std::uint64_t Image::revision() const {
    return revision_;
}

std::uint64_t Image::source_revision() const {
    return source_revision_;
}

void Image::set_status(std::string status) {
    status_ = std::move(status);
}

const std::string& Image::status() const {
    return status_;
}

std::string Image::suggested_output_path() const {
    if (source_path_.empty()) {
        return "processed.png";
    }

    const std::size_t separator = source_path_.find_last_of("/\\");
    const std::size_t extension = source_path_.find_last_of('.');
    const std::size_t stemEnd = extension != std::string::npos &&
                                        (separator == std::string::npos || extension > separator)
                                    ? extension
                                    : source_path_.size();
    return source_path_.substr(0, stemEnd) + "_processed.png";
}

const std::vector<ImageFilterType>& Image::filters() const {
    return filters_;
}
