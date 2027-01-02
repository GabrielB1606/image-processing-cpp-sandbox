#include "image_pipeline.hpp"

#include "image_filter.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <string_view>
#include <utility>

namespace {

#ifndef PDI_SHADER_DIRECTORY
#define PDI_SHADER_DIRECTORY "shaders"
#endif

std::string load_shader_source(const std::filesystem::path &path,
                               std::string &error) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    error = "Could not open shader file: " + path.string();
    return {};
  }

  std::string source((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());
  if (!file && !file.eof()) {
    error = "Could not read shader file: " + path.string();
    return {};
  }
  if (source.empty()) {
    error = "Shader file is empty: " + path.string();
    return {};
  }
  return source;
}

GLuint compile_shader(GLenum type, const std::string &source,
                      std::string_view shaderName, std::string &error) {
  const GLuint shader = glCreateShader(type);
  if (shader == 0) {
    error = "Could not create an OpenGL shader.";
    return 0;
  }

  const char *sourceText = source.c_str();
  glShaderSource(shader, 1, &sourceText, nullptr);
  glCompileShader(shader);

  GLint compiled = GL_FALSE;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (compiled == GL_TRUE) {
    return shader;
  }

  GLint logLength = 0;
  glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
  std::string log(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
  glGetShaderInfoLog(shader, logLength, nullptr, log.data());
  error = "Could not compile " + std::string(shaderName) + ": " + log;
  glDeleteShader(shader);
  return 0;
}

void configure_texture(GLuint texture, int width, int height,
                       const void *pixels) {
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, pixels);
}

} // namespace

ImagePipeline::~ImagePipeline() {
  if (shaderProgram_ != 0) {
    glDeleteProgram(shaderProgram_);
  }
  if (vertexArray_ != 0) {
    glDeleteVertexArrays(1, &vertexArray_);
  }
  release_textures();
}

bool ImagePipeline::process(const Image &image) {
  if (!image.loaded()) {
    status_.clear();
    return true;
  }
  if (hasProcessedRevision_ && processedRevision_ == image.revision()) {
    return true;
  }

  if (!ensure_textures(image.width(), image.height())) {
    return false;
  }

  const auto &filters = image.filters();
  const bool canAppend =
      hasProcessedRevision_ &&
      processedSourceRevision_ == image.source_revision() &&
      filters.size() == processedFilters_.size() + 1 &&
      std::equal(processedFilters_.begin(), processedFilters_.end(),
                 filters.begin());

  if (canAppend) {
    const ImageFilterType filter = filters.back();
    if (ImageFilter::is_gpu(filter)) {
      const GLuint inputTexture =
          resultIsGpu_ ? targetTextures_[finalTargetIndex_] : sourceTexture_;
      const int targetIndex = resultIsGpu_ ? 1 - finalTargetIndex_ : 0;
      if (!apply_gpu_filter(inputTexture, targetIndex, filter)) {
        return false;
      }
      resultIsGpu_ = true;
      finalTargetIndex_ = targetIndex;
      finalPixels_.clear();
    } else {
      std::vector<std::uint8_t> currentPixels;
      try {
        if (resultIsGpu_) {
          currentPixels.resize(image.source_pixels().size());
        } else {
          currentPixels = finalPixels_;
        }
      } catch (const std::bad_alloc &) {
        set_error("Not enough memory to process this image.");
        return false;
      }
      if (resultIsGpu_ && !read_target(finalTargetIndex_, currentPixels)) {
        return false;
      }
      if (!ImageFilter::apply_cpu(currentPixels, image.width(), image.height(),
                                  filter)) {
        set_error("The filter stack contains an unknown filter.");
        return false;
      }
      resultIsGpu_ = false;
      finalTargetIndex_ = -1;
      finalPixels_.swap(currentPixels);
      upload_source(finalPixels_);
    }
  } else {
    std::vector<std::uint8_t> currentPixels;
    try {
      currentPixels = image.source_pixels();
    } catch (const std::bad_alloc &) {
      set_error("Not enough memory to process this image.");
      return false;
    }

    bool currentResultIsGpu = false;
    int currentTargetIndex = -1;

    for (const ImageFilterType filter : filters) {
      if (ImageFilter::is_gpu(filter)) {
        if (!currentResultIsGpu) {
          upload_source(currentPixels);
        }

        const int targetIndex = currentResultIsGpu ? 1 - currentTargetIndex : 0;
        const GLuint inputTexture = currentResultIsGpu
                                        ? targetTextures_[currentTargetIndex]
                                        : sourceTexture_;
        if (!apply_gpu_filter(inputTexture, targetIndex, filter)) {
          return false;
        }
        currentResultIsGpu = true;
        currentTargetIndex = targetIndex;
        continue;
      }

      if (currentResultIsGpu) {
        if (!read_target(currentTargetIndex, currentPixels)) {
          return false;
        }
        currentResultIsGpu = false;
        currentTargetIndex = -1;
      }

      if (!ImageFilter::apply_cpu(currentPixels, image.width(), image.height(),
                                  filter)) {
        set_error("The filter stack contains an unknown filter.");
        return false;
      }
    }

    resultIsGpu_ = currentResultIsGpu;
    finalTargetIndex_ = currentResultIsGpu ? currentTargetIndex : -1;
    if (currentResultIsGpu) {
      finalPixels_.clear();
    } else {
      finalPixels_.swap(currentPixels);
      upload_source(finalPixels_);
    }
  }

  try {
    processedFilters_ = filters;
  } catch (const std::bad_alloc &) {
    set_error("Not enough memory to cache the filter stack.");
    return false;
  }

  processedRevision_ = image.revision();
  processedSourceRevision_ = image.source_revision();
  hasProcessedRevision_ = true;
  status_.clear();
  return true;
}

bool ImagePipeline::save_png(Image &image, const std::string &utf8Path) {
  if (!process(image)) {
    image.set_status(status_);
    return false;
  }
  if (!image.loaded()) {
    image.set_status("Load an image before saving.");
    return false;
  }

  if (!resultIsGpu_) {
    return image.save_png(utf8Path, finalPixels_);
  }

  std::vector<std::uint8_t> pixels;
  try {
    pixels.resize(image.source_pixels().size());
  } catch (const std::bad_alloc &) {
    image.set_status("Not enough memory to save this image.");
    return false;
  }
  if (!read_target(finalTargetIndex_, pixels)) {
    image.set_status(status_);
    return false;
  }
  return image.save_png(utf8Path, pixels);
}

GLuint ImagePipeline::texture() const {
  if (!hasProcessedRevision_) {
    return 0;
  }
  if (resultIsGpu_ && finalTargetIndex_ >= 0) {
    return targetTextures_[finalTargetIndex_];
  }
  return sourceTexture_;
}

const std::string &ImagePipeline::status() const { return status_; }

bool ImagePipeline::ensure_textures(int width, int height) {
  if (width_ == width && height_ == height && sourceTexture_ != 0 &&
      targetFramebuffers_[0] != 0 && targetFramebuffers_[1] != 0) {
    return true;
  }

  if (sourceTexture_ == 0) {
    glGenTextures(1, &sourceTexture_);
  }
  if (targetTextures_[0] == 0) {
    glGenTextures(1, &targetTextures_[0]);
  }
  if (targetTextures_[1] == 0) {
    glGenTextures(1, &targetTextures_[1]);
  }
  if (targetFramebuffers_[0] == 0) {
    glGenFramebuffers(1, &targetFramebuffers_[0]);
  }
  if (targetFramebuffers_[1] == 0) {
    glGenFramebuffers(1, &targetFramebuffers_[1]);
  }
  if (sourceTexture_ == 0 || targetTextures_[0] == 0 ||
      targetTextures_[1] == 0 || targetFramebuffers_[0] == 0 ||
      targetFramebuffers_[1] == 0) {
    set_error("Could not allocate GPU image buffers.");
    return false;
  }

  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  configure_texture(sourceTexture_, width, height, nullptr);

  for (int i = 0; i < 2; ++i) {
    configure_texture(targetTextures_[i], width, height, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, targetFramebuffers_[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           targetTextures_[i], 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glBindTexture(GL_TEXTURE_2D, 0);
      set_error("Could not create a complete GPU filter framebuffer.");
      return false;
    }
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  width_ = width;
  height_ = height;
  hasProcessedRevision_ = false;
  return true;
}

bool ImagePipeline::ensure_shader() {
  if (shaderProgram_ != 0) {
    return true;
  }

  const std::filesystem::path shaderDirectory = PDI_SHADER_DIRECTORY;
  std::string error;
  const std::filesystem::path vertexPath = shaderDirectory / "fullscreen.vert";
  const std::filesystem::path fragmentPath = shaderDirectory / "filter.frag";
  const std::string vertexSource = load_shader_source(vertexPath, error);
  if (vertexSource.empty()) {
    set_error(std::move(error));
    return false;
  }
  const std::string fragmentSource = load_shader_source(fragmentPath, error);
  if (fragmentSource.empty()) {
    set_error(std::move(error));
    return false;
  }

  const GLuint vertexShader =
      compile_shader(GL_VERTEX_SHADER, vertexSource, vertexPath.string(), error);
  if (vertexShader == 0) {
    set_error(std::move(error));
    return false;
  }

  const GLuint fragmentShader = compile_shader(
      GL_FRAGMENT_SHADER, fragmentSource, fragmentPath.string(), error);
  if (fragmentShader == 0) {
    glDeleteShader(vertexShader);
    set_error(std::move(error));
    return false;
  }

  const GLuint program = glCreateProgram();
  if (program == 0) {
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    set_error("Could not create the GPU filter program.");
    return false;
  }
  glAttachShader(program, vertexShader);
  glAttachShader(program, fragmentShader);
  glLinkProgram(program);
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);

  GLint linked = GL_FALSE;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (linked != GL_TRUE) {
    GLint logLength = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<std::size_t>(logLength > 1 ? logLength : 1),
                    '\0');
    glGetProgramInfoLog(program, logLength, nullptr, log.data());
    glDeleteProgram(program);
    set_error("Could not link the GPU filter program: " + log);
    return false;
  }

  shaderProgram_ = program;
  textureUniform_ = glGetUniformLocation(shaderProgram_, "sourceTexture");
  filterUniform_ = glGetUniformLocation(shaderProgram_, "filterType");
  glGenVertexArrays(1, &vertexArray_);
  if (vertexArray_ == 0 || textureUniform_ < 0 || filterUniform_ < 0) {
    glDeleteProgram(shaderProgram_);
    shaderProgram_ = 0;
    set_error("Could not initialize the GPU filter pipeline.");
    return false;
  }
  return true;
}

bool ImagePipeline::apply_gpu_filter(GLuint inputTexture, int targetIndex,
                                     ImageFilterType filter) {
  if (!ensure_shader()) {
    return false;
  }

  glBindFramebuffer(GL_FRAMEBUFFER, targetFramebuffers_[targetIndex]);
  glViewport(0, 0, width_, height_);
  glDisable(GL_BLEND);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_SCISSOR_TEST);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glUseProgram(shaderProgram_);
  glUniform1i(textureUniform_, 0);
  glUniform1i(filterUniform_, filter == ImageFilterType::GpuGrayscale ? 0 : 1);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, inputTexture);
  glBindVertexArray(vertexArray_);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return true;
}

bool ImagePipeline::read_target(int targetIndex,
                                std::vector<std::uint8_t> &pixels) {
  if (targetIndex < 0 || targetIndex > 1 ||
      pixels.size() != static_cast<std::size_t>(width_) *
                           static_cast<std::size_t>(height_) * 4) {
    set_error("Could not read the GPU filter result.");
    return false;
  }

  glBindFramebuffer(GL_FRAMEBUFFER, targetFramebuffers_[targetIndex]);
  glReadBuffer(GL_COLOR_ATTACHMENT0);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return true;
}

void ImagePipeline::upload_source(const std::vector<std::uint8_t> &pixels) {
  glBindTexture(GL_TEXTURE_2D, sourceTexture_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_, GL_RGBA,
                  GL_UNSIGNED_BYTE, pixels.data());
  glBindTexture(GL_TEXTURE_2D, 0);
}

void ImagePipeline::release_textures() {
  if (sourceTexture_ != 0) {
    glDeleteTextures(1, &sourceTexture_);
    sourceTexture_ = 0;
  }
  if (targetTextures_[0] != 0 || targetTextures_[1] != 0) {
    glDeleteTextures(2, targetTextures_);
    targetTextures_[0] = 0;
    targetTextures_[1] = 0;
  }
  if (targetFramebuffers_[0] != 0 || targetFramebuffers_[1] != 0) {
    glDeleteFramebuffers(2, targetFramebuffers_);
    targetFramebuffers_[0] = 0;
    targetFramebuffers_[1] = 0;
  }
}

void ImagePipeline::set_error(std::string message) {
  status_ = std::move(message);
  hasProcessedRevision_ = false;
}
