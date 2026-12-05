# Building with Visual Studio/VSCode

It is possible to build the examples and test programs using Visual Studio/VSCode.

## *Required* : Install dependencies

On Windows, we use [vcpkg](https://github.com/microsoft/vcpkg) to install the dependencies for morphplot, which are OpenGL, Freetype and GLFW3.

### Install vcpkg

vcpkg is a package manager for C++ libraries. It can be used to download and install the required dependencies for the examples and test programs.

To install vcpkg, follow [Part 1. and Part 2. of Microsoft's instructions here](https://learn.microsoft.com/en-gb/vcpkg/get_started/get-started).

### *Optional* Install Qt5

To use Qt with morphplot, you need to install the Qt SDK using the [official installer](https://download.qt.io/official_releases/online_installers/).

Then add the Qt bin directory to the system PATH environment variable, and set the environment variable `QT5_DIR` to the Qt installation directory.

## Build with VisualStudio

After vcpkg is cloned, bootstrapped and you've set the VCPKG_ROOT environment variable, VisualStudio 2025 or 2026 will use the CMakePresets.json and vcpkg.json files that are part of the morphplot repository.

You should need only to clone morphplot (and its submodules) using a git client of your choice, then open the morphplot folder with VisualStudio.
VisualStudio should recognise the fact that it's a CMake driven project, and set it up, downloading the dependencies it needs with vcpkg.

Alternatively, you can build in a terminal:

``` cmake
cmake -B build
cmake --build build --config Release
```
