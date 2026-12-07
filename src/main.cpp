#include "image.hpp"
#include "ui.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <array>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

namespace {

struct AppState {
    Image image;
    bool showDemo = false;
    std::string droppedPath;
    std::array<char, 1024> outputPath{};
};

AppState* app = nullptr;

void on_drop(GLFWwindow*, int count, const char** paths) {
    if (app && count > 0 && paths && paths[0]) {
        app->droppedPath = paths[0];
    }
}

void copy_output_path(AppState& state) {
    const std::string suggested = state.image.suggested_output_path();
    const std::size_t count = std::min(suggested.size(), state.outputPath.size() - 1);
    std::memcpy(state.outputPath.data(), suggested.data(), count);
    state.outputPath[count] = '\0';
}

void upload_image(const Image& image, GLuint& texture) {
    if (!image.loaded()) {
        if (texture != 0) {
            glDeleteTextures(1, &texture);
            texture = 0;
        }
        return;
    }

    if (texture == 0) {
        glGenTextures(1, &texture);
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, image.pixels());
}

} // namespace

int main(int argc, char** argv) {
    if (!glfwInit()) {
        std::fprintf(stderr, "Could not initialize GLFW.\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(1280, 800, "PDI Studio", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Could not create an OpenGL 3.3 window.\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "Could not load OpenGL functions with GLAD.\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    AppState state;
    app = &state;
    glfwSetDropCallback(window, on_drop);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 3.0f;
    ImGui::GetStyle().FrameRounding = 3.0f;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    if (argc > 1 && state.image.load(argv[1])) {
        copy_output_path(state);
    }

    GLuint texture = 0;
    std::uint64_t uploadedRevision = 0;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        if (!state.droppedPath.empty()) {
            const std::string path = std::exchange(state.droppedPath, {});
            if (state.image.load(path)) {
                copy_output_path(state);
            }
        }
        if (uploadedRevision != state.image.revision()) {
            upload_image(state.image, texture);
            uploadedRevision = state.image.revision();
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        draw_ui(state.image, state.showDemo, state.outputPath.data(), state.outputPath.size(),
                texture);
        ImGui::Render();

        int framebufferWidth = 0;
        int framebufferHeight = 0;
        glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
        glViewport(0, 0, framebufferWidth, framebufferHeight);
        glClearColor(0.075f, 0.09f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    if (texture != 0) {
        glDeleteTextures(1, &texture);
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
