//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct Figure : te::poly<Figure> {
  using te::poly<Figure>::poly;

  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
};

struct NamedFigure : Figure {
  using Figure::Figure;

  int name() const {
    return te::call<int>([](auto const &self) { return self.name(); }, *this);
  }
};

struct Disk {
  int area() const { return 9; }
  int name() const { return 1; }
};

int main() { return NamedFigure{Disk{}}.name(); }
