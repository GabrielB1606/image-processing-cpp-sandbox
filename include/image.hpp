#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

enum class ImageFilterType : std::uint8_t {
  Grayscale,
  Reverse,
  GpuGrayscale,
  GpuReverse,
  CpuGrayscale = Grayscale,
  CpuReverse = Reverse,
  OpenCvGrayscale = 128,
  OpenCvGaussianBlur,
  OpenCvDftSpectrum,
  OpenCvDftLowPass,
};

class ImagePipeline;

class Image {
public:
  bool load(const std::string &utf8Path);
  bool reset();
  bool add_filter(ImageFilterType filter);
  bool remove_filter(std::size_t index);
  bool move_filter(std::size_t from, std::size_t to);
  bool save_png(const std::string &utf8Path,
                std::span<const std::uint8_t> rgbaPixels);

  bool loaded() const;
  int width() const;
  int height() const;
  const std::vector<std::uint8_t> &source_pixels() const;
  std::uint64_t revision() const;
  std::uint64_t source_revision() const;
  const std::string &status() const;
  std::string suggested_output_path() const;
  const std::vector<ImageFilterType> &filters() const;

private:
  friend class ImagePipeline;

  void set_status(std::string status);

  int width_ = 0;
  int height_ = 0;
  std::vector<std::uint8_t> original_;
  std::vector<ImageFilterType> filters_;
  std::string source_path_;
  std::string status_;
  std::uint64_t revision_ = 0;
  std::uint64_t source_revision_ = 0;
};
