module;
#include <new>
#include <vector>
export module m;
export template <typename T>
int g (T) { std::vector<T> v; v.push_back (T{}); return (int)v.size(); }
