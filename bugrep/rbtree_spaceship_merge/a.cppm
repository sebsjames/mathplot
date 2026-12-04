module;
#include <set>
export module a;
export void fa () { std::set<unsigned> s; s.insert (1u); } // set<unsigned>::operator<=> declared, return type undeduced
