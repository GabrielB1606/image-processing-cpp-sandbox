#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class ImageFilterType : std::uint8_t { Grayscale, Reverse };

class ImageFilter;

class Image {
public:
  bool load(const std::string &utf8Path);
  bool reset();
  bool add_filter(ImageFilterType filter);
  bool remove_filter(std::size_t index);
  bool move_filter(std::size_t from, std::size_t to);
  bool save_png(const std::string &utf8Path);

  bool loaded() const;
  int width() const;
  int height() const;
  const std::uint8_t *pixels() const;
  std::uint64_t revision() const;
  const std::string &status() const;
  std::string suggested_output_path() const;
  const std::vector<ImageFilterType> &filters() const;

private:
  friend class ImageFilter;

  void replay_filters();

  int width_ = 0;
  int height_ = 0;
  std::vector<std::uint8_t> original_;
  std::vector<std::uint8_t> pixels_;
  std::vector<ImageFilterType> filters_;
  std::string source_path_;
  std::string status_;
  std::uint64_t revision_ = 0;
};
