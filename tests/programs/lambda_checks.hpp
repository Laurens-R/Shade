//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_LAMBDA_CHECKS_HPP
#define SHADE_LAMBDA_CHECKS_HPP

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include "run_source.hpp"

/// `check` counts what is right. Anything that is wrong makes the count negative. `text` makes a string with memory of its own.
inline constexpr std::string_view lambda_functions = R"(
i32 count;
func check(bool b) { count = b ? count + 1 : -1000; }
func text(i32 x) -> string { return "text " + string(x); }
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }
func call(ref func() f) { f(); }
func ask(ref func() -> bool f) -> bool { return f(); }
func twice(i32 x) -> i32 { return x * 2; }
)";

/// Runs the statements in a block at module level and in a function, where a lambda captures the variables. The count must be right each time, and no block of memory may be left.
inline void expect_local_checks(const std::string_view declarations, const std::string_view statements, const int32_t count) {
    const std::string start = std::string(lambda_functions) + std::string(declarations);
    expect_run(std::format("{}\n{{ {} }}\nif (count != {}) {{ exit 1; }}", start, statements, count), "exit code 0");
    expect_run(std::format("{}\nfunc test() {{ {} }}\nfunc main() {{ test(); if (count != {}) {{ exit 1; }} }}", start, statements, count), "exit code 0");
}

inline void expect_local_checks(const std::string_view statements, const int32_t count) {
    expect_local_checks("", statements, count);
}

/// The same, and also as module-level statements outside a block, where a lambda uses the variables directly.
inline void expect_checks(const std::string_view declarations, const std::string_view statements, const int32_t count) {
    expect_run(std::format("{}{}\n{}\nif (count != {}) {{ exit 1; }}", lambda_functions, declarations, statements, count), "exit code 0");
    expect_local_checks(declarations, statements, count);
}

inline void expect_checks(const std::string_view statements, const int32_t count) {
    expect_checks("", statements, count);
}

#endif //SHADE_LAMBDA_CHECKS_HPP
