module;
#include <complex>
export module m;
export template <typename T>
T g (T a) { std::complex<T> x{a, 1}, y{1, a}; return (x / y).real(); }
