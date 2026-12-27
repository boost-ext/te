//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct DoubleArea {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
  int double_area() const {
    return te::call<int>(
        [](auto const &self) {
          // self is the Sheet here, and not the interface
          return 2 * te::call<int>(
                         [](auto const &self) { return self.area(); }, self);
        },
        *this);
  }
};

struct Sheet {
  int side;
  int area() const { return side * side; }
};

int main() { return te::poly<DoubleArea>{Sheet{3}}.double_area(); }
