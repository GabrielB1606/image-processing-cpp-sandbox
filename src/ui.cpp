#include "ui.hpp"
#include "image_filter.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

namespace {

constexpr ImGuiID dockspaceId = 0x50444953;

void setup_default_dock_layout() {
  if (ImGui::DockBuilderGetNode(dockspaceId)) {
    return;
  }

  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
  ImGui::DockBuilderSetNodePos(dockspaceId, viewport->WorkPos);
  ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

  ImGuiID controlsNode = 0;
  ImGuiID imageNode = 0;
  ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.25f, &controlsNode,
                              &imageNode);
  ImGui::DockBuilderDockWindow("Controls", controlsNode);
  ImGui::DockBuilderDockWindow("Image", imageNode);
  ImGui::DockBuilderFinish(dockspaceId);
}

void draw_dropzone() {
  const ImVec2 size = ImGui::GetContentRegionAvail();
  ImGui::BeginChild("Canvas", size, true, ImGuiWindowFlags_NoScrollbar);

  const ImVec2 canvas = ImGui::GetWindowPos();
  const ImVec2 canvasSize = ImGui::GetWindowSize();
  const ImVec2 boxSize(360.0f, 124.0f);
  const ImVec2 min(canvas.x + (canvasSize.x - boxSize.x) * 0.5f,
                   canvas.y + (canvasSize.y - boxSize.y) * 0.5f);
  const ImVec2 max(min.x + boxSize.x, min.y + boxSize.y);
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(min, max, IM_COL32(34, 42, 46, 255), 4.0f);
  draw->AddRect(min, max, IM_COL32(100, 146, 148, 255), 4.0f, 0, 1.0f);

  const char *title = "Drop an image here";
  const char *detail = "PNG, JPG, BMP, TGA and other stb_image formats";
  const ImVec2 titleSize = ImGui::CalcTextSize(title);
  const ImVec2 detailSize = ImGui::CalcTextSize(detail);
  draw->AddText(ImVec2(min.x + (boxSize.x - titleSize.x) * 0.5f, min.y + 36.0f),
                IM_COL32(232, 238, 235, 255), title);
  draw->AddText(
      ImVec2(min.x + (boxSize.x - detailSize.x) * 0.5f, min.y + 68.0f),
      IM_COL32(164, 180, 177, 255), detail);

  ImGui::EndChild();
}

void draw_image(const Image &image, unsigned int texture) {
  const ImVec2 available = ImGui::GetContentRegionAvail();
  ImGui::BeginChild("Canvas", available, true, ImGuiWindowFlags_NoScrollbar);

  const ImVec2 canvas = ImGui::GetContentRegionAvail();
  if (canvas.x <= 0.0f || canvas.y <= 0.0f) {
    ImGui::EndChild();
    return;
  }

  const float scale = std::min(canvas.x / static_cast<float>(image.width()),
                               canvas.y / static_cast<float>(image.height()));
  const ImVec2 imageSize(static_cast<float>(image.width()) * scale,
                         static_cast<float>(image.height()) * scale);
  const ImVec2 cursor = ImGui::GetCursorPos();
  ImGui::SetCursorPos(ImVec2(cursor.x + (canvas.x - imageSize.x) * 0.5f,
                             cursor.y + (canvas.y - imageSize.y) * 0.5f));
  ImGui::Image(static_cast<ImTextureID>(static_cast<std::intptr_t>(texture)),
               imageSize, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));

  ImGui::EndChild();
}

void draw_filter_stack(Image &image) {
  ImGui::SeparatorText("Filters");

  if (ImGui::Button("Add CPU grayscale", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::CpuGrayscale);
  }
  if (ImGui::Button("Add CPU reverse", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::CpuReverse);
  }
  if (ImGui::Button("Add GPU grayscale", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::GpuGrayscale);
  }
  if (ImGui::Button("Add GPU reverse", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::GpuReverse);
  }
  if (ImGui::Button("Add OpenCV grayscale", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::OpenCvGrayscale);
  }
  if (ImGui::Button("Add OpenCV Gaussian blur", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::OpenCvGaussianBlur);
  }
  if (ImGui::Button("Add OpenCV DFT spectrum", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::OpenCvDftSpectrum);
  }
  if (ImGui::Button("Add OpenCV DFT low-pass", ImVec2(-1.0f, 0.0f))) {
    image.add_filter(ImageFilterType::OpenCvDftLowPass);
  }
  ImGui::BeginDisabled(image.filters().empty());
  if (ImGui::Button("Clear filters", ImVec2(-1.0f, 0.0f))) {
    image.reset();
  }
  ImGui::EndDisabled();

  ImGui::SeparatorText("Filter stack");
  if (image.filters().empty()) {
    ImGui::TextDisabled("No filters applied.");
    return;
  }

  std::optional<std::size_t> removeIndex;
  std::optional<std::pair<std::size_t, std::size_t>> moveIndices;
  const float rowWidth =
      std::max(80.0f, ImGui::GetContentRegionAvail().x - 28.0f);
  const auto &filters = image.filters();
  for (std::size_t i = 0; i < filters.size(); ++i) {
    ImGui::PushID(static_cast<int>(i));
    ImGui::Selectable(ImageFilter::name(filters[i]), false,
                      ImGuiSelectableFlags_None, ImVec2(rowWidth, 0.0f));
    if (ImGui::BeginDragDropSource()) {
      ImGui::SetDragDropPayload("IMAGE_FILTER_INDEX", &i, sizeof(i));
      ImGui::Text("%s", ImageFilter::name(filters[i]));
      ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget()) {
      if (const ImGuiPayload *payload =
              ImGui::AcceptDragDropPayload("IMAGE_FILTER_INDEX");
          payload && payload->IsDelivery()) {
        const std::size_t from =
            *static_cast<const std::size_t *>(payload->Data);
        if (from < filters.size() && from != i) {
          moveIndices = std::pair{from, i};
        }
      }
      ImGui::EndDragDropTarget();
    }

    ImGui::SameLine();
    if (ImGui::SmallButton("x")) {
      removeIndex = i;
    }
    ImGui::PopID();
  }

  if (removeIndex) {
    image.remove_filter(*removeIndex);
  } else if (moveIndices) {
    image.move_filter(moveIndices->first, moveIndices->second);
  }
}

} // namespace

void draw_ui(Image &image, bool &showDemo, char *outputPath,
             std::size_t outputPathSize, ImagePipeline &pipeline) {
  setup_default_dock_layout();
  ImGui::DockSpaceOverViewport(dockspaceId, ImGui::GetMainViewport());

  ImGui::Begin("Controls");
  ImGui::Checkbox("Show ImGui demo", &showDemo);
  if (image.loaded()) {
    ImGui::Text("%d x %d", image.width(), image.height());
    ImGui::TextUnformatted("Output PNG");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText("##OutputPNG", outputPath, outputPathSize);
    if (ImGui::Button("Save PNG")) {
      pipeline.save_png(image, outputPath);
    }
    draw_filter_stack(image);
    const std::string &message =
        pipeline.status().empty() ? image.status() : pipeline.status();
    if (!message.empty()) {
      ImGui::TextWrapped("%s", message.c_str());
    }
  }
  ImGui::End();

  ImGui::Begin("Image");
  if (image.loaded()) {
    if (pipeline.texture() != 0) {
      draw_image(image, pipeline.texture());
    } else {
      ImGui::TextWrapped("%s", pipeline.status().c_str());
    }
  } else {
    draw_dropzone();
  }
  ImGui::End();

  if (showDemo) {
    ImGui::ShowDemoWindow(&showDemo);
  }
}
