#!/bin/bash
# GCC 15.3.1: error: no match for 'operator-' (vector<int>::iterator - vector<int>::iterator)
# GCC 16.2.1, trunk: OK.  Adding '#include <vector>' to main.cpp also makes GCC 15 accept it.
CXX=${CXX:-/opt/gcc-15/bin/g++}
set -e
${CXX} -std=c++20 -fmodules -c m.cppm -o m.o
${CXX} -std=c++20 -fmodules -c main.cpp -o main.o
${CXX} m.o main.o -o a.out && echo "compiled OK"
