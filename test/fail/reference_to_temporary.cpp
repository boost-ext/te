//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include <string>
#include "boost/te.hpp"

namespace te = boost::te;

struct Named {
  std::string const &name() const {
    return te::call<std::string const &>(
        [](auto const &self) -> decltype(auto) { return self.name(); }, *this);
  }
};

struct Wrong {
  std::string name() const { return "temporary"; }
};

int main() { te::poly<Named>{Wrong{}}.name(); }
