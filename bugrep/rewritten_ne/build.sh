#!/bin/bash
# Fails with GCC 14.3, 15.2, 15.3.1; passes with GCC 16.2.1 and trunk.
CXX=${CXX:-/opt/gcc-15/bin/g++}
set -e
${CXX} -std=c++20 -fmodules -c m.cppm -o m.o
${CXX} -std=c++20 -fmodules -c main.cpp -o main.o
${CXX} m.o main.o -o a.out && echo "compiled OK"
