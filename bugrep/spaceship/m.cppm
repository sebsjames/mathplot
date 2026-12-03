module;
#include <compare>
export module m;
export template <typename T>
void f (T x) { x <=> 1; }
