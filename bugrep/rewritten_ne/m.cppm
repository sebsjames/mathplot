export module m;
struct S {};
bool operator== (S, S) { return true; }
export template <typename T>
bool f (T) { return S{} != S{}; }
