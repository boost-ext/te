//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include <string>
#include "boost/te.hpp"

namespace te = boost::te;

struct Named {
  std::string name() const {
    return te::call<std::string>([](auto const &self) { return self.name(); },
                                 *this);
  }
};

struct Wrong {
  int name() const { return 42; }
};

int main() { te::poly<Named>{Wrong{}}.name(); }
