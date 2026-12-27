//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#include "boost/te.hpp"

namespace te = boost::te;

struct FirstBase {};
struct SecondBase {};

// The Microsoft ABI does not put this class at the start of te::poly. It would
// need __declspec(empty_bases).
struct TwoBasesArea : FirstBase, SecondBase {
  int area() const {
    return te::call<int>([](auto const &self) { return self.area(); }, *this);
  }
};

struct Board {
  int area() const { return 9; }
};

int main() { return te::poly<TwoBasesArea>{Board{}}.area(); }
