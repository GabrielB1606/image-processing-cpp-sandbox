# PDI Studio

A small C++26 image-processing starter built with GLFW, OpenGL 4.6, GLAD, Dear ImGui's docking branch, stb, and OpenCV.
Drop an image onto the window, add and reorder filters, then save the current result as PNG.

## Requirements

- CMake 3.25 or newer
- GCC/G++ and GDB
- Python 3 and Jinja2 (used by GLAD's build-time generator)
- Git and an internet connection for the first CMake configure
- OpenGL 4.6 drivers and GLFW's platform build dependencies on Linux
- MinGW-w64 GCC/G++ and GDB on Windows

## Build on Linux

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
./build/linux-debug/pdi_studio
```

You can also pass an image path on startup:

```sh
./build/linux-debug/pdi_studio ./image.jpg
```

For an optimized build:

```sh
cmake --preset linux-release
cmake --build --preset linux-release
./build/linux-release/pdi_studio
```

## Build on Windows with MinGW

Run these commands in a terminal where MinGW-w64's `gcc`, `g++`, and `gdb` are on `PATH`:

```powershell
cmake --preset windows-mingw-debug
cmake --build --preset windows-mingw-debug
.\build\windows-mingw-debug\pdi_studio.exe
```

For an optimized build:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
.\build\windows-release\pdi_studio.exe
```

## Debug with GDB

Linux:

```sh
gdb --args ./build/linux-debug/pdi_studio ./image.jpg
```

Windows PowerShell:

```powershell
gdb --args .\build\windows-mingw-debug\pdi_studio.exe .\image.jpg
```

Debug presets include debug symbols; Release presets enable optimization. CMake fetches pinned
GLFW, GLAD, Dear ImGui, stb, and the OpenCV `core` and `imgproc` modules into the build directory.

## VS Code, Cursor, and Antigravity

Install the recommended CMake Tools and C/C++ extensions listed in `.vscode/extensions.json`.
Open the project folder, select a configure preset with `CMake: Select Configure Preset`, and
configure/build once. CMake Tools provides the active compiler, C++26 standard, and dependency
include paths to IntelliSense. CMake also exports a `compile_commands.json` into each preset's
build directory. The initial build generates GLAD's OpenGL headers for code completion.

Image pixels are decoded to RGBA with `stb_image`. CPU and GPU filter operations share one
ordered stack. Appending applies only the new filter; removing or reordering replays the stack
from the original pixels. GPU filters use GLSL passes with ping-pong framebuffer textures;
CPU/GPU transitions read back or upload pixels as needed. The final texture is cached for
display, and PNG output reads back when the final result is on the GPU. Grayscale and RGB color
inversion are included as examples. PNG output uses
`stb_image_write`. GLFW's file-drop callback accepts paths from the desktop without opening a
file picker. GPU shader sources live in `shaders/fullscreen.vert` and `shaders/filter.frag`.
The first-run dock layout places Controls on the left and Image in the remaining workspace.
OpenCV examples include grayscale, Gaussian blur, a centered log-magnitude DFT spectrum, and a
DFT low-pass filter that transforms each color channel and preserves alpha.
