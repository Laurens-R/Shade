//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALCULATION_PROGRAMS_HPP
#define SHADE_CALCULATION_PROGRAMS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "run_source.hpp"

/// `left operation right` must give the result, with both operands in a variable of the type.
struct calculation {
    std::string type;
    std::string left;
    std::string operation;
    std::string right;
    std::string result;
};

/// Runs each calculation as an operator and as a compound assignment.
inline void expect_calculations(const std::vector<calculation> &calculations) {
    for (const auto &[type, left, operation, right, result] : calculations) {
        const auto variables = type + " a = " + left + "; " + type + " b = " + right + "; ";
        expect_exit_code_of_statements(variables + "exit a " + operation + " b == " + result + ";", 1);
        expect_exit_code_of_statements(variables + "a " + operation + "= b; exit a == " + result + ";", 1);
    }
}

/// Compares `a` with `b` in every way. The exit code is one of the constants below.
inline const std::string comparisons = R"(
i32 result = 0;
if (a < b) { result += 1; }
if (a <= b) { result += 2; }
if (a != b) { result += 4; }
if (a > b) { result += 8; }
if (a >= b) { result += 16; }
if (a == b) { result += 32; }
exit result;)";
constexpr int32_t is_less = 1 + 2 + 4;
constexpr int32_t is_greater = 4 + 8 + 16;
constexpr int32_t is_equal = 2 + 16 + 32;
/// One of the values is NaN.
constexpr int32_t is_not_ordered = 4;

#endif //SHADE_CALCULATION_PROGRAMS_HPP
