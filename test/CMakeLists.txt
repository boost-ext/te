#
# Copyright (c) 2018-2019 Kris Jusiak (kris at jusiak dot net)
#
# Distributed under the Boost Software License, Version 1.0.
# (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
#
include_directories(${CMAKE_CURRENT_LIST_DIR})

test(te)

# The build of fail/${name}.cpp must stop with this message
function(test_does_not_compile name message)
  add_executable(fail_${name} EXCLUDE_FROM_ALL fail/${name}.cpp)
  add_test(NAME fail_${name}
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target fail_${name} --config $<CONFIG>)
  set_tests_properties(fail_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "${message}" RESOURCE_LOCK build)
endfunction()

test_does_not_compile(result_not_convertible "does not return a type that converts to R")
test_does_not_compile(reference_to_temporary "R is a reference, but the erased function returns a temporary")
test_does_not_compile(nested_call "this te::call is compiled after the function table")
if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  # MSVC compiles the constructor of te::poly last and is right in C++17
  test_does_not_compile(late_function_template "this te::call is compiled after the function table")
endif()
test_does_not_compile(self_is_poly "'self' must be .this of the interface")
test_does_not_compile(self_is_other_poly "'self' must be .this of the interface")
test_does_not_compile(interface_with_data "the interface must be an empty class")
test_does_not_compile(interface_with_virtual_function "the interface must be an empty class")
test_does_not_compile(interface_with_same_base_twice "the interface must be an empty class")
test_does_not_compile(self_is_erased_object "'self' must be .this of the interface")
if (MSVC)
  test_does_not_compile(interface_with_two_bases "the interface must be an empty class")
endif()
