#!/bin/bash
# GCC 15.3.1, 16.2.1 and trunk: error: no match for 'operator/' (std::complex<float> / std::complex<float>)
# clang 20: OK.  Fix: add 'namespace sm { using std::operator/; }'-style non-exported
# using-declaration to the module purview, or a 'using std::operator/;' inside g().
CXX=${CXX:-/opt/gcc-15/bin/g++}
set -e
${CXX} -std=c++20 -fmodules -c m.cppm -o m.o
${CXX} -std=c++20 -fmodules -c main.cpp -o main.o
${CXX} m.o main.o -o a.out && echo "compiled OK"
