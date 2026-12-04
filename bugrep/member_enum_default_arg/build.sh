#!/bin/bash
# GCC 15.2.0: error: conflicting default argument for 'vv@v<float>::wrapdata w'
# GCC 15.3.1, 16.2.1: OK.
# Workaround: define the enum at namespace scope and alias it in the class
# (using wrapdata = vv_wrapdata;), or replace the default with an extra overload.
CXX=${CXX:-/usr/bin/g++-15}
set -e
for f in v a b c; do ${CXX} -std=c++20 -fmodules -c $f.cppm; done
echo "compiled OK"
