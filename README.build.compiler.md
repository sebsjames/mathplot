# Minimum compiler versions

morphplot makes extensive use of C++-20, including C++ modules.

C++ modules has been a big task for compiler and build-system developers to support.

For this reason, your compiler will need to be very up to date.

I have had to write one or two workarounds, some of which had no effect on morphplot functionality, some of which meant I had to temporarily remove functionality for some platforms.

## Tested compiler versions

morphplot will compile with Clang 20 and up and GCC 15.2 and up.

| OS           | Compiler | Version | Result and reason                        |
| :-------:    | :------: | :-----: | ---------------------------------------- |
| Ubuntu 24.04 | g++      | 15.2 (upstream)   | Success (some targets omitted) |
| Ubuntu 24.04 | g++      | 15.2 (PPA)   | Success |
| Ubuntu 24.04 | g++      | 15.3 (upstream)    | Success |
| Ubuntu 24.04 | g++      | 16.1 (upstream)   | Success |
| Ubuntu 24.04 | g++      | 16.2 (upstream)    | Success |
| Ubuntu 24.04 | clang++  | 20.0 (packaged)   | Success |
| Ubuntu 26.04 | clang++  | 20.0 (packaged)   | Success |
| Ubuntu 24.04 | clang++  | 22.0 (upstream)   | Success |
| Mac          | clang++  | Apple Xcode   | Fails (no module support) |
| Mac          | clang++  | 22.0 (brew)   | Success (OpenGL 4.3 targets omitted) |
| Windows      | VisualStudio | 17.14.36510.44 | Fails |
| Windows      | VisualStudio | 18.x | Fails |

## Build with clang

```bash
mkdir build_clang
cd build_clang
CC=clang-20 CXX=clang++-20 cmake .. -GNinja
ninja
```

## Build with gcc

If you're using Ubuntu's packaged GCC 15:
```bash
mkdir build_gcc
cd build_gcc
CC=gcc-15 CXX=g++-15 cmake .. -GNinja
ninja
```

If you compiled GCC yourself, you should add an extra option to the cmake command to ensure that the matching libstdc++ is linked at runtime:

```bash
mkdir build_gcc
cd build_gcc
CC=/opt/gcc-master/bin/gcc CXX=/opt/gcc-master/bin/g++ cmake .. -GNinja \
   -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath,/opt/gcc-master/lib64"
ninja
```
