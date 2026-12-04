#!/bin/bash
# GCC 15.2.0: error: conflicting deduced return type for imported declaration 'auto std::operator<=>(const _Rb_tree<unsigned...>&, ...)'
# GCC 15.3.1, 16.2.1: OK.
# Workaround: give the set<set<unsigned>> an explicit comparator (at namespace scope - a local
# struct comparator in a member function ICEs 15.2), or force the deduction in module a too.
CXX=${CXX:-/usr/bin/g++-15}
set -e
${CXX} -std=c++20 -fmodules -c a.cppm
${CXX} -std=c++20 -fmodules -c b.cppm
${CXX} -std=c++20 -fmodules -c c.cppm && echo "compiled OK"
