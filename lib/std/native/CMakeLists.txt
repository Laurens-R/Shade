#the C++ side of the standard library. See /docs/runtime/standard-library.md
project(shade_std LANGUAGES CXX)

add_library(shade_std STATIC
        print_functions.cpp
        print_functions.hpp
        standard_library.cpp
        standard_library.hpp)
target_link_libraries(shade_std PUBLIC shade_runtime)
