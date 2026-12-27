//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct HasArea {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
  bool larger_than(HasArea const &other) const {
    return te::call<bool>(
        [](auto const &self, HasArea const &other) {
          return self.area() >
                 te::call<int>([](auto const &o) { return o.area(); }, other);
        },
        *this, other);
  }
};

struct Field {
  int area() const { return 9; }
};

int main() {
  te::poly<HasArea> field{Field{}};
  return field.larger_than(field);
}
