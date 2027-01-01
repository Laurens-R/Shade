//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <shared/utils/number_text.hpp>

#include "standard_program.hpp"

namespace {
    /// Collects conditions for one program, so that not every value needs its own.
    class math_program {
        private:
            std::vector<std::string> p_conditions;

        public:
            void add(const std::string &condition) {
                p_conditions.push_back(condition);
            }

            /// The program must give exactly the same as C++.
            template <typename type>
            void expect_value(const std::string &expression, const type expected) {
                if (std::isnan(expected)) {
                    add(expression + " != " + expression);
                } else if (std::isinf(expected)) {
                    add(expression + (expected > 0 ? " == 1.0 / zero" : " == -1.0 / zero"));
                } else {
                    add(expression + " == " + get_literal(expected));
                }
            }

            template <typename type>
            static std::string get_literal(const type value) {
                const std::string text(shade::number_text::get(value));

                return std::is_same_v<type, float> ? "f32(" + text + ")" : text;
            }

            void run() const {
                std::string source = "import \"$lib/std/math.shade\";\nf64 zero = 0.0;\n";

                for (const auto &condition : p_conditions) {
                    //the exit code would not have room for the number of the condition
                    source += "if (!(" + condition + ")) { string nothing; exit i32(lengthof(nothing)); }\n";
                }

                for (const bool is_debug_build : {true, false}) {
                    const auto description = describe_standard_run(source, is_debug_build);
                    EXPECT_EQ(description, "exit code 0");

                    //the line of the error leads to the condition
                    if (const std::string start = "runtime error: main.shade:"; description.starts_with(start)) {
                        ADD_FAILURE() << p_conditions.at(std::stoul(description.substr(start.length())) - 3);
                    }
                }
            }
    };

    template <typename type>
    void expect_function(const std::string &name, type (*const function)(type), const std::vector<type> &values) {
        SCOPED_TRACE(name);
        math_program program;

        for (const auto value : values) {
            program.expect_value("std::math::" + name + "(" + math_program::get_literal(value) + ")", function(value));
        }

        program.run();
    }

    template <typename type>
    void expect_function(const std::string &name, type (*const function)(type, type), const std::vector<type> &values) {
        SCOPED_TRACE(name);
        math_program program;

        for (const auto first : values) {
            for (const auto second : values) {
                program.expect_value("std::math::" + name + "(" + math_program::get_literal(first) + ", " + math_program::get_literal(second) + ")", function(first, second));
            }
        }

        program.run();
    }

    template <typename type>
    class standard_math : public testing::Test {
    };

    using number_types = testing::Types<float, double>;
    TYPED_TEST_SUITE(standard_math, number_types);
}

TYPED_TEST(standard_math, host_functions) {
    using type = TypeParam;
    const std::vector<type> values = {type(0), type(0.1), type(-0.1), type(0.5), type(-0.5), type(1), type(-1), type(1.5), type(-1.5), type(2), type(2.5), type(-2.5), type(3.7), type(10), type(-10), type(100), type(1000), type(1e10), type(1e-10)};
    expect_function<type>("sin", [](type x) { return std::sin(x); }, values);
    expect_function<type>("cos", [](type x) { return std::cos(x); }, values);
    expect_function<type>("tan", [](type x) { return std::tan(x); }, values);
    expect_function<type>("asin", [](type x) { return std::asin(x); }, values);
    expect_function<type>("acos", [](type x) { return std::acos(x); }, values);
    expect_function<type>("atan", [](type x) { return std::atan(x); }, values);
    expect_function<type>("atan2", [](type y, type x) { return std::atan2(y, x); }, values);
    expect_function<type>("sinh", [](type x) { return std::sinh(x); }, values);
    expect_function<type>("cosh", [](type x) { return std::cosh(x); }, values);
    expect_function<type>("tanh", [](type x) { return std::tanh(x); }, values);
    expect_function<type>("asinh", [](type x) { return std::asinh(x); }, values);
    expect_function<type>("acosh", [](type x) { return std::acosh(x); }, values);
    expect_function<type>("atanh", [](type x) { return std::atanh(x); }, values);
    expect_function<type>("pow_real", [](type x, type y) { return std::pow(x, y); }, values);
    expect_function<type>("sqrt", [](type x) { return std::sqrt(x); }, values);
    expect_function<type>("cbrt", [](type x) { return std::cbrt(x); }, values);
    expect_function<type>("hypot", [](type x, type y) { return std::hypot(x, y); }, values);
    expect_function<type>("exp", [](type x) { return std::exp(x); }, values);
    expect_function<type>("exp2", [](type x) { return std::exp2(x); }, values);
    expect_function<type>("log", [](type x) { return std::log(x); }, values);
    expect_function<type>("log2", [](type x) { return std::log2(x); }, values);
    expect_function<type>("log10", [](type x) { return std::log10(x); }, values);
    expect_function<type>("floor", [](type x) { return std::floor(x); }, values);
    expect_function<type>("ceil", [](type x) { return std::ceil(x); }, values);
    expect_function<type>("trunc", [](type x) { return std::trunc(x); }, values);
    expect_function<type>("round", [](type x) { return std::round(x); }, values);
}

TYPED_TEST(standard_math, whole_powers) {
    using type = TypeParam;
    math_program program;

    //these are exact, so each way to calculate them gives the same
    for (uint32_t exponent = 0; exponent <= 64; ++exponent) {
        for (const type base : {type(2), type(-2), type(0.5), type(1), type(-1), type(0)}) {
            program.expect_value("std::math::pow(" + math_program::get_literal(base) + ", " + std::to_string(exponent) + ")", static_cast<type>(std::pow(base, static_cast<type>(exponent))));
        }
    }

    program.expect_value("std::math::pow(" + math_program::get_literal(type(3)) + ", 5)", type(243));
    program.expect_value("std::math::pow(" + math_program::get_literal(type(1.5)) + ", 3)", type(3.375));
    program.expect_value("std::math::pow(" + math_program::get_literal(type(-1)) + ", 4294967295)", type(-1));
    program.expect_value("std::math::pow(" + math_program::get_literal(type(2)) + ", 4294967295)", std::numeric_limits<type>::infinity());
    program.expect_value("std::math::pow(" + math_program::get_literal(type(0.5)) + ", 4294967295)", type(0));
    program.expect_value("std::math::pow2(" + math_program::get_literal(type(1.1)) + ")", type(1.1) * type(1.1));
    program.run();
}

TYPED_TEST(standard_math, abs) {
    using type = TypeParam;
    math_program program;

    for (const type value : {type(0), type(1.5), type(-1.5), std::numeric_limits<type>::max(), std::numeric_limits<type>::lowest(), std::numeric_limits<type>::denorm_min()}) {
        program.expect_value("std::math::abs(" + math_program::get_literal(value) + ")", std::abs(value));
    }

    program.run();
}

TEST(standard_math_values, digits_of_an_f64) {
    //none of these goes through an `f32`
    math_program program;
    program.add("std::math::sqrt(2.0) == 1.4142135623730951");
    program.add("std::math::acos(0.0) == 1.5707963267948966");
    program.add("std::math::atan(1.0) == 0.7853981633974483");
    program.add("std::math::pow2(1.1) == 1.2100000000000002");
    program.add("std::math::pi_64 == 3.141592653589793");
    program.add("std::math::pi2_64 == 6.283185307179586");
    program.add("std::math::pi_half_64 == 1.5707963267948966");
    program.add("std::math::pi_quarter_64 == 0.7853981633974483");
    program.run();
}

TEST(standard_math_values, types) {
    expect_standard_run(add_conditions(R"(
import "$lib/std/math.shade";
func is_single(f32 x) -> bool { return true; }
func is_single(f64 x) -> bool { return false; }
f32 single = 4.0;
f64 double = 4.0;
i32 whole = 4;
u32 exponent = 2;
)", {
        "is_single(std::math::sqrt(single)) && !is_single(std::math::sqrt(double)) && !is_single(std::math::sqrt(whole))",
        "is_single(std::math::pow(single, exponent)) && !is_single(std::math::pow(double, exponent))",
        "is_single(std::math::pow2(single)) && !is_single(std::math::pow2(double))",
        "is_single(std::math::atan2(single, single)) && !is_single(std::math::acos(double)) && !is_single(std::math::atan(double))",
        //the variables of the caller do not change
        "double == 4.0 && exponent == 2"
    }), all_conditions_hold);
}

TEST(standard_math_values, not_a_number_and_zero) {
    expect_standard_run(add_conditions(R"(
import "$lib/std/math.shade";
f64 zero = 0.0;
f64 nothing = zero / zero;
)", {
        "std::math::sqrt(nothing) != std::math::sqrt(nothing)",
        "std::math::abs(nothing) != std::math::abs(nothing)",
        "std::math::pow(nothing, 0) == 1.0",
        "std::math::pow(nothing, 1) != std::math::pow(nothing, 1)",
        "std::math::pow_real(nothing, 0.0) == 1.0 && std::math::pow_real(1.0, nothing) == 1.0",
        "std::math::pow_real(-2.0, 3.0) == -8.0 && std::math::pow_real(4.0, 0.5) == 2.0 && std::math::pow_real(2.0, -1.0) == 0.5",
        "std::math::pow_real(-2.0, 0.5) != std::math::pow_real(-2.0, 0.5)",
        "1.0 / std::math::abs(-zero) > 0.0",
        "std::math::max(nothing, 1.0) == 1.0 && std::math::min(nothing, 1.0) == 1.0",
        "std::math::abs(-1.0 / zero) == 1.0 / zero"
    }), all_conditions_hold);
}
