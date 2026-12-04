module;
#include <set>
export module b;
export void fb () { std::set<std::set<unsigned>> t; t.insert (std::set<unsigned>{}); } // forces deduction of set<unsigned>::operator<=>
