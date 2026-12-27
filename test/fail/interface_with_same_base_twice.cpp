//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct Common {};
struct Left : Common {};
struct Right : Common {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
};

// Two objects of type Common cannot have the same address, so Right is not at
// the start of te::poly
struct CommonTwice : Left, Right {
  CommonTwice() { te::extends<Right>(*this); }
};

struct Panel {
  int area() const { return 9; }
};

int main() { return te::poly<CommonTwice>{Panel{}}.area(); }
