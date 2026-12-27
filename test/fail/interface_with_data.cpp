//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct CountedArea {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
  int calls = 0;
};

struct Brick {
  int area() const { return 9; }
};

int main() { return te::poly<CountedArea>{Brick{}}.area(); }
