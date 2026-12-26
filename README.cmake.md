# Building your code with mathplot

mathplot is built with C++ 20 modules.
This means that the build toolchain must be 'modules aware'.
CMake has supported C++ 20 modules since version 3.28.5; I use CMake as the standard build system for mathplot.
The [mathplot_template](https://github.com/sebsjames/mathplot_template) repository contains a good example CMakeLists.txt file to get started with.

Here's a breakdown of that file.

## Preamble

First, we define our cmake minimum version, define a project name, and specifty that the project uses C++ and C (the C is for glad).

We set the `CMAKE_CXX_STANDARD` to C++ 20.

```cmake
#
# This is an example CMakeLists.txt file to compile a program against mathplot
#
# Mathplot provides all its functionality as modules. What you do is
# compile these modules - the mathplot core - into a library. You then
# compile your own program, importing the mathplot features you need
# and linking to this library.
#
cmake_minimum_required(VERSION 3.28.5 FATAL_ERROR)

# Give your project a name. Specify language CXX (for maths, mathplot and your code) and also C (for glad)
project(mathplot_template LANGUAGES CXX C)

# mathplot uses c++-20 language features
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
```

## Libraries

We have to find the libraries OpenGL, glfw3 and Freetype with CMake's `find_package`.

```cmake
#
# Find the libraries which will be needed by mathplot
#

set(OpenGL_GL_PREFERENCE "GLVND") # Following `cmake --help-policy CMP0072`
find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(Freetype REQUIRED)
```

## Define submodule locations

It's not absolutely necessary to do this, but it's useful to define some variables with the paths to the repositories that are required when compiling a program that uses mathplot. Here, we define `MPLOT_SOURCE_DIR` with the path to mathplot and `MATHS_SOURCE_DIR` with the path to [sebsjames/maths](https://github.com/sebsjames/maths).

```cmake
#
# Define locations of our submodules, located in extern/
#

set(MPLOT_SOURCE_DIR "${PROJECT_SOURCE_DIR}/extern/mathplot" CACHE PATH "The path to sebsjames/mathplot")
set(MATHS_SOURCE_DIR "${PROJECT_SOURCE_DIR}/extern/maths" CACHE PATH "The path to sebsjames/maths")
```

## Set up the compiler flags

Here, I have a split to either initialize VisualStudio-friendly, or gcc/clang-friendly compiler flags.

Then, there is the addition of a definition of `MPLOT_FONTS_DIR` and a couple of OpenGL definitions that a required by mathplot.

```cmake
#
# Set compiler flags
#

# Compiler-specific flags
if(CMAKE_CXX_COMPILER_ID MATCHES MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT MATCHES MSVC)
  # Visual Studio compilers
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DNOMINMAX /EHsc /Zc:__cplusplus")
else()
  # Otherwise assume a GCC compiler (or a GCC mimic like Clang).
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -g -O3 -Wno-unused-result -Wno-unknown-pragmas -Wfatal-errors")
endif()

# Tell the program where the mathplot fonts are, to compile them into the binary
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DMPLOT_FONTS_DIR=\"\\\"${MPLOT_SOURCE_DIR}/fonts\\\"\"")

# Additional GL compiler flags.
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DGL3_PROTOTYPES -DGL_GLEXT_PROTOTYPES")
```

## Pulling in lists of module files

This is the most noticable 'modules difference' in the CMake.
To use mathplot you need the repositories sebsjames/maths and sebsjames/mathplot.
For example, if you want to use the class `mplot::Visual`, provided by the module import `mplot.visual`, the build system needs to know it must compile all the modules that `mplot.visual` depends on.
This is achieved by making lists of module code file paths and placing these lists in CMake variables.
I have a scheme for doing this, which is to make a cmake file called `module_definitions.cmake` in each repository, containing a macro `setup_module_variables_for_*`.
The macro defines variables such as `MPLOT_CORE_MODULES` (in `setup_module_variables_for_mathplot`) and `SM_VEC_MODULES` (in `setup_module_variables_for_maths`).
These variables have to contain file paths to the module code files, so you have to pass the source directory paths that were defined earlier in the file.

```cmake
#
# Define lists of module files to build. We pull in some definitions
# of variables that list the modules in maths and mathplot
#

# Include maths module defs by running the sebsjames/maths macro 'setup_module_variables_for_maths'
include(${MATHS_SOURCE_DIR}/cmake/module_definitions.cmake)
setup_module_variables_for_maths (${MATHS_SOURCE_DIR})
# Include mathplot module defs by running two macros from sebsjames/mathplot
include(${MPLOT_SOURCE_DIR}/cmake/module_definitions.cmake)
setup_module_variables_for_mathplot (${MPLOT_SOURCE_DIR} ${MATHS_SOURCE_DIR})
```

## Two libraries that have to be compiled

We compile the glad headers that give access to the OpenGL functions in your binary graphics driver into a small static library.

We also compile a static library containing fonts.

These two libraries are essentially 'boilerplate' for a mathplot program.

```cmake
#
# Compile two 'boilerplate' libraries - glad and the mathplot fontdata
#

# For mathplot, we must build the glad library here
add_library(glad STATIC ${MPLOT_SOURCE_DIR}/mplot/glad/gl.c)
target_include_directories(glad AFTER PRIVATE ${MPLOT_SOURCE_DIR})

# We have to build the mathplot fonts data library - this packs up
# some TTF fonts into an object file; they're unpacked at runtime.
add_library(mplot_fontdata STATIC ${MPLOT_SOURCE_DIR}/mplot/VisualFaceAsm.cpp)
target_include_directories(mplot_fontdata AFTER PRIVATE ${MPLOT_SOURCE_DIR})
```

## Compile mathplot into a library

You *can* compile your modules into your CMake executable target, but I prefer to make a library.

In this example, we compile the mathplot core modules, plus the `GraphVisual` module into a library called `mathplot_modules`. We then link OpenGL, Freetype, GLFW and our two static libraries, glad and mplot_fontdata.

```cmake
#
# Compile a library with the mathplot features we want
#

# Define a list of the modules we wish to compile into our library
set(MY_MATHPLOT_MODULES
  ${MPLOT_CORE_MODULES}
  ${MPLOT_SOURCE_DIR}/mplot/GraphVisual.cppm  # The example uses a GraphVisual
)
# De-duplicate the list
list(REMOVE_DUPLICATES MY_MATHPLOT_MODULES)
# Add a library called mathplot_modules (STATIC or SHARED)
add_library(mathplot_modules STATIC)
# Attach the list of modules to the library
target_sources(mathplot_modules
  PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${MY_MATHPLOT_MODULES}
)
# Set the include directories used when compiling this library
target_include_directories(mathplot_modules AFTER PRIVATE ${OPENGL_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS} ${MPLOT_SOURCE_DIR})
# Link the OpenGL, Freetype and GLFW libraries to this internal library
target_link_libraries(mathplot_modules OpenGL::GL Freetype::Freetype glfw glad mplot_fontdata)
```
## The executable target

Lastly, compile a program that imports `mplot.visual` and `mplot.graphvisual`, linking mathplot_modules for all the mathplot functionality.

```cmake
#
# Now it's time to define how we will compile the program prog1
#

# The sample is compiled from a single c++ file
add_executable(prog1 prog1.cpp)

# Link our internal library mathplot_modules
target_link_libraries(prog1 mathplot_modules)
```
