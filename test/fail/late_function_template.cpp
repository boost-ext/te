//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct Printer {
  int flush() const {
    return te::call<int>([](auto const &self) { return self.flush(); }, *this);
  }
  template <class T>
  int print(T const &t) const {
    return te::call<int>(
        [](auto const &self, auto const &t) { return self.print(t); }, *this, t);
  }
};

struct Console {
  int flush() const { return 0; }
  template <class T>
  int print(T const &) const {
    return 1;
  }
};

int main() {
  te::poly<Printer> printer{Console{}};
  return printer.flush() + printer.print(42);
}
