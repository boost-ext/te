//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct Polygon {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
};

struct Triangle {
  int area() const { return 9; }
  int sides() const { return 3; }
};

int sides(te::poly<Polygon> const &polygon) {
  return te::call<int>([](auto const &self) { return self.sides(); }, polygon);
}

int main() { return sides(Triangle{}); }
