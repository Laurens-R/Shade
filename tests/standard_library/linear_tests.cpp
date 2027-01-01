//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "standard_program.hpp"

namespace {
    /// The program is inside the module, so that the conditions are short. `is(v, x, y)` is exact, and `near(v, x, y)` allows for rounding.
    void expect_all(const std::vector<std::string_view> &conditions) {
        std::string source = R"(
import "$lib/std/linear.shade";

module std {
    module math {
        const f32 f32_largest = 3.4028235e+38;

        func v(f32 x, f32 y) -> vec2f { return { x = x, y = y }; }
        func is(vec2f a, f32 x, f32 y) -> bool { return a.x == x && a.y == y; }
        func near(f32 a, f32 b) -> bool { return abs(a - b) < 0.00001; }
        func near(vec2f a, f32 x, f32 y) -> bool { return near(a.x, x) && near(a.y, y); }

        func find_wrong_condition() -> i32 {
)";
        size_t number = 0;

        for (const auto condition : conditions) {
            source += "if (!(" + std::string(condition) + ")) { return " + std::to_string(++number) + "; }\n";
        }

        expect_standard_run(source + "return 200;\n}\n}\n}\nexit std::math::find_wrong_condition();", all_conditions_hold);
    }
}

TEST(standard_linear, making) {
    expect_all({
        "is(vec2f_zero(), 0.0, 0.0)",
        "is(vec2f_identity(), 1.0, 1.0)",
        "is(vec2f_from_angle(0.0), 1.0, 0.0)",
        "near(vec2f_from_angle(pi_half), 0.0, 1.0)",
        "near(vec2f_from_angle(-pi_quarter), 0.70710678, -0.70710678)"
    });
}

TEST(standard_linear, calculating) {
    expect_all({
        "is(add(v(1.0, 2.0), v(3.0, 5.0)), 4.0, 7.0)",
        "is(sub(v(1.0, 2.0), v(3.0, 5.0)), -2.0, -3.0)",
        "is(mul(v(1.0, 2.0), v(3.0, 5.0)), 3.0, 10.0)",
        "is(div(v(3.0, 10.0), v(2.0, 5.0)), 1.5, 2.0)",
        "is(mul(v(1.0, -2.0), 3.0), 3.0, -6.0)",
        "is(div(v(3.0, -6.0), 2.0), 1.5, -3.0)",
        "is(negate(v(1.0, -2.0)), -1.0, 2.0)",
        "dot(v(1.0, 2.0), v(3.0, 5.0)) == 13.0",
        "dot(v(1.0, 2.0), v(-2.0, 1.0)) == 0.0",
        "cross(v(1.0, 0.0), v(0.0, 1.0)) == 1.0 && cross(v(0.0, 1.0), v(1.0, 0.0)) == -1.0",
        "cross(v(2.0, 3.0), v(4.0, 5.0)) == -2.0",
        "is(perpendicular(v(3.0, 4.0)), -4.0, 3.0)",
        "is(mul(v(1.0, 2.0), { x = 2.0, y = 2.0 }), 2.0, 4.0)"
    });
}

TEST(standard_linear, lengths) {
    expect_all({
        "length_of(v(3.0, -4.0)) == 5.0 && length_squared(v(3.0, -4.0)) == 25.0",
        "length_of(vec2f_zero()) == 0.0",
        "distance(v(1.0, 1.0), v(4.0, 5.0)) == 5.0 && distance_squared(v(1.0, 1.0), v(4.0, 5.0)) == 25.0",
        "near(normalize(v(3.0, -4.0)), 0.6, -0.8)",
        "is(normalize(v(0.0, -7.0)), 0.0, -1.0)",
        "near(with_length(v(3.0, 4.0), 10.0), 6.0, 8.0)",
        "near(limit_length(v(3.0, 4.0), 2.5), 1.5, 2.0)",
        "is(limit_length(v(3.0, 4.0), 5.0), 3.0, 4.0) && is(limit_length(v(3.0, 4.0), 9.0), 3.0, 4.0)",
        "is(limit_length(v(3.0, 4.0), 0.0), 0.0, 0.0)"
    });
}

TEST(standard_linear, no_direction) {
    expect_all({
        "is(normalize(vec2f_zero()), 0.0, 0.0)",
        "is(with_length(vec2f_zero(), 5.0), 0.0, 0.0)",
        "is(limit_length(vec2f_zero(), 5.0), 0.0, 0.0)",
        "angle(vec2f_zero()) == 0.0",
        "is(project(v(1.0, 2.0), vec2f_zero()), 0.0, 0.0) && is(reject(v(1.0, 2.0), vec2f_zero()), 1.0, 2.0)"
    });
}

TEST(standard_linear, large_and_small) {
    //the squares of these do not fit in an `f32`
    expect_all({
        "length_of(v(3e30, 4e30)) == 5e30",
        "length_of(v(3e-30, 4e-30)) == 5e-30",
        "near(normalize(v(3e30, 4e30)), 0.6, 0.8) && near(normalize(v(3e-30, -4e-30)), 0.6, -0.8)",
        "near(normalize(v(f32_largest, f32_largest)), 0.70710678, 0.70710678)",
        "distance(v(-3e30, 0.0), v(0.0, 4e30)) == 5e30",
        "near(angle_between(v(1e30, 0.0), v(0.0, 1e30)), pi_half)",
        "near(div(project(v(3e30, 4e30), v(1e30, 0.0)), 1e30), 3.0, 0.0)"
    });
}

TEST(standard_linear, angles) {
    expect_all({
        "angle(v(2.0, 0.0)) == 0.0",
        "near(angle(v(1.0, 1.0)), pi_quarter)",
        "near(angle(v(-1.0, 1.0)), 3.0 * pi_quarter)",
        "near(angle(v(-1.0, -1.0)), -3.0 * pi_quarter)",
        "near(angle(v(1.0, -1.0)), -pi_quarter)",
        "near(angle(v(-1.0, 0.0)), pi)",
        "near(angle_between(v(1.0, 0.0), v(0.0, 5.0)), pi_half)",
        "near(angle_between(v(0.0, 5.0), v(1.0, 0.0)), -pi_half)",
        //the short way around, also past the negative x-axis
        "near(angle_between(v(-1.0, 1.0), v(-1.0, -1.0)), pi_half)",
        "angle_between(v(2.0, 3.0), v(2.0, 3.0)) == 0.0",
        "near(rotate(v(1.0, 2.0), pi_half), -2.0, 1.0)",
        "near(rotate(v(1.0, 2.0), pi), -1.0, -2.0)",
        "near(rotate(v(1.0, 2.0), -pi_half), 2.0, -1.0)",
        "is(rotate(v(1.0, 2.0), 0.0), 1.0, 2.0)",
        "near(rotate_around(v(2.0, 1.0), v(1.0, 1.0), pi_half), 1.0, 2.0)",
        "near(angle(vec2f_from_angle(2.5)), 2.5)"
    });
}

TEST(standard_linear, moving) {
    expect_all({
        "is(lerp(v(1.0, 2.0), v(3.0, 6.0), 0.5), 2.0, 4.0)",
        //exact, although these numbers have no exact value
        "is(lerp(v(0.1, 0.7), v(0.3, 1e10), 0.0), 0.1, 0.7) && is(lerp(v(0.1, 1e10), v(0.3, 0.7), 1.0), 0.3, 0.7)",
        "is(lerp(v(1.0, 2.0), v(3.0, 6.0), 2.0), 5.0, 10.0) && is(lerp(v(1.0, 2.0), v(3.0, 6.0), -1.0), -1.0, -2.0)",
        "near(move_towards(v(0.0, 0.0), v(3.0, 4.0), 2.5), 1.5, 2.0)",
        "is(move_towards(v(0.0, 0.0), v(3.0, 4.0), 5.0), 3.0, 4.0) && is(move_towards(v(0.0, 0.0), v(3.0, 4.0), 99.0), 3.0, 4.0)",
        "is(move_towards(v(1.0, 2.0), v(3.0, 4.0), 0.0), 1.0, 2.0) && is(move_towards(v(3.0, 4.0), v(3.0, 4.0), 1.0), 3.0, 4.0)",
        "near(project(v(3.0, 4.0), v(10.0, 0.0)), 3.0, 0.0) && near(reject(v(3.0, 4.0), v(10.0, 0.0)), 0.0, 4.0)",
        "near(project(v(2.0, 0.0), v(-1.0, -1.0)), 1.0, 1.0) && near(reject(v(2.0, 0.0), v(-1.0, -1.0)), 1.0, -1.0)",
        "is(reflect(v(1.0, -1.0), v(0.0, 1.0)), 1.0, 1.0)",
        "is(reflect(v(1.0, -1.0), v(0.0, -1.0)), 1.0, 1.0)",
        "is(reflect(v(3.0, 2.0), v(-1.0, 0.0)), -3.0, 2.0)"
    });
}

TEST(standard_linear, separate) {
    expect_all({
        "is(min(v(1.0, 5.0), v(2.0, 3.0)), 1.0, 3.0) && is(max(v(1.0, 5.0), v(2.0, 3.0)), 2.0, 5.0)",
        "is(clamp(v(-5.0, 5.0), v(-1.0, -2.0), v(1.0, 2.0)), -1.0, 2.0)",
        "is(abs(v(-1.5, 2.5)), 1.5, 2.5)",
        "is(floor(v(-1.5, 2.5)), -2.0, 2.0) && is(ceil(v(-1.5, 2.5)), -1.0, 3.0)",
        "is(trunc(v(-1.5, 2.5)), -1.0, 2.0) && is(round(v(-1.5, 2.5)), -2.0, 3.0)"
    });
}

TEST(standard_linear, comparing) {
    expect_all({
        "equals(v(1.0, 2.0), v(1.0, 2.0)) && !equals(v(1.0, 2.0), v(1.0, 2.5)) && !equals(v(1.0, 2.0), v(1.5, 2.0))",
        "is_near(v(1.0, 1.0), v(4.0, 5.0), 5.0) && !is_near(v(1.0, 1.0), v(4.0, 5.0), 4.9)",
        "is_near(v(1.0, 2.0), v(1.0, 2.0), 0.0)"
    });
}
