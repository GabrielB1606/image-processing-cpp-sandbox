#pragma once

#include "image.hpp"

#include <glad/gl.h>

#include <cstdint>
#include <string>
#include <vector>

class ImagePipeline {
public:
  ImagePipeline() = default;
  ~ImagePipeline();

  ImagePipeline(const ImagePipeline &) = delete;
  ImagePipeline &operator=(const ImagePipeline &) = delete;

  bool process(const Image &image);
  bool save_png(Image &image, const std::string &utf8Path);

  GLuint texture() const;
  const std::string &status() const;

private:
  bool ensure_textures(int width, int height);
  bool ensure_shader();
  bool apply_gpu_filter(GLuint inputTexture, int targetIndex,
                        ImageFilterType filter);
  bool read_target(int targetIndex, std::vector<std::uint8_t> &pixels);
  void upload_source(const std::vector<std::uint8_t> &pixels);
  void release_textures();
  void set_error(std::string message);

  GLuint sourceTexture_ = 0;
  GLuint targetTextures_[2]{};
  GLuint targetFramebuffers_[2]{};
  GLuint vertexArray_ = 0;
  GLuint shaderProgram_ = 0;
  GLint textureUniform_ = -1;
  GLint filterUniform_ = -1;
  int width_ = 0;
  int height_ = 0;
  std::uint64_t processedRevision_ = 0;
  std::uint64_t processedSourceRevision_ = 0;
  bool hasProcessedRevision_ = false;
  bool resultIsGpu_ = false;
  int finalTargetIndex_ = -1;
  std::vector<std::uint8_t> finalPixels_;
  std::vector<ImageFilterType> processedFilters_;
  std::string status_;
};
