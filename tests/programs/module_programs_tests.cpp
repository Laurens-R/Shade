//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(module_programs, statements_run_in_the_order_of_the_source) {
    expect_exit_code(R"(
i32 trace = 0;
func add(i32 digit) { trace = trace * 10 + digit; }

add(1);

module a {
    add(2);

    module b {
        add(3);
    }

    add(4);
}

func main() {
    add(7);
    exit trace;
}

module a {
    add(5);
}

add(6);)", 1234567);
}

TEST(module_programs, main_is_not_called_after_an_exit) {
    expect_exit_code("func main() { exit 4; }\nexit 3;", 3);
    expect_exit_code("func stop() -> i32 { exit 5; }\ni32 a = stop();\nfunc main() { exit 4; }", 5);
}

TEST(module_programs, main_uses_the_variables_of_modules) {
    expect_exit_code("i32 a = 1;\nmodule m { i32 b = 2; }\ni32 c = m::b + a;\nfunc main() { c += 10; exit c * 10 + m::b; }", 132);
    expect_exit_code("module m { func main() { exit 3; } }\nfunc main() { exit 4; }", 4);
}

TEST(module_programs, variables_of_all_types_do_not_overlap) {
    expect_exit_code(R"(
bool a = true;
i64 b = -9223372036854775808;
u8 c = 255;
f64 d = 1.5;
i16 e = -32768;
f32 f = -2.5;
i8 g = -128;
u64 h = 18446744073709551615;
bool i = false;
i32 j = -2147483648;
u16 k = 65535;
u32 l = 4294967295;

func check() -> i32 {
    if (!a) { return 1; }
    if (b != -9223372036854775808) { return 2; }
    if (c != 255) { return 3; }
    if (d != 1.5) { return 4; }
    if (e != -32768) { return 5; }
    if (f != -2.5) { return 6; }
    if (g != -128) { return 7; }
    if (h != 18446744073709551615) { return 8; }
    if (i) { return 9; }
    if (j != -2147483648) { return 10; }
    if (k != 65535) { return 11; }
    if (l != 4294967295) { return 12; }
    return 0;
}

i32 first = check();
//writes every variable again, in another order
l = 4294967295; c = 255; b = -9223372036854775808; i = false; k = 65535; a = true;
g = -128; e = -32768; j = -2147483648; d = 1.5; h = 18446744073709551615; f = -2.5;
exit first * 100 + check();)", 0);
}

TEST(module_programs, function_changes_a_variable) {
    expect_exit_code("module counter {\n    i32 value = 10;\n    func next() -> i32 { value += 1; return value; }\n}\ncounter::next();\ncounter::value *= 2;\ncounter::value++;\nexit counter::next();", 24);
}

TEST(module_programs, function_uses_a_variable_before_its_declaration_has_run) {
    //the parameter hides from the compiler that the variable is used
    expect_exit_code(R"(
func get(bool is_used) -> i32 { if (is_used) { return limit; } return -1; }
i32 before = get(true);
i32 limit = 10;
exit before * 100 + get(true);)", 10);
    expect_exit_code(R"(
func change(bool is_used) { if (is_used) { limit = 99; } }
func get(bool is_used) -> i32 { if (is_used) { return limit; } return -1; }
change(true);
i32 before = get(true);
i32 limit = 10;
exit before * 100 + limit;)", 9910);
}

TEST(module_programs, declaration_without_a_value_gives_the_zero_value) {
    expect_exit_code(R"(
func change(bool is_used) { if (is_used) { limit = 99; } }
change(true);
i32 limit;
exit limit;)", 0);
}

TEST(module_programs, name_lookup) {
    expect_exit_code(R"(
i32 level = 1;
func get() -> i32 { return 1; }

module a {
    i32 level = 2;
    func get() -> i32 { return 2; }

    module b {
        func get_level() -> i32 { return level * 10 + get(); }
        func get_global_level() -> i32 { return ::level * 10 + ::get(); }
    }
}

exit a::b::get_level() * 100 + ::a::b::get_global_level();)", 2211);
}

TEST(module_programs, local_variable_hides_a_module_variable) {
    expect_exit_code("i32 level = 1;\nfunc get(i32 level) -> i32 { level += 5; return level * 10 + ::level; }\nexit get(2) * 10 + level;", 711);
    expect_exit_code("i32 level = 1;\nfunc get() -> i32 { i32 result = level; { i32 level = 7; result = result * 10 + level; } return result * 10 + level; }\nexit get();", 171);
}

TEST(module_programs, private_declarations) {
    expect_exit_code("module m {\n    private i32 secret = 42;\n    private func helper() -> i32 { return secret; }\n    func run() -> i32 { return helper(); }\n}\nexit m::run();", 42);
}

TEST(module_programs, functions_with_the_same_name_in_different_modules) {
    expect_exit_code("module a { func get() -> i32 { return 1; } }\nmodule b { func get() -> i32 { return 2; } }\nexit a::get() * 10 + b::get();", 12);
    expect_exit_code("module m { func twice<T>(T x) -> T { return x * 2; } }\nexit m::twice<u8>(200);", 144);
}

TEST(module_programs, statements_with_a_block) {
    expect_exit_code(R"(
i32 total = 0;

module m {
    i32 start = 3;

    for (i32 i = start; i > 0; --i) {
        i32 square = i * i;
        total += square;
    }

    if (total == 14) {
        i32 extra = 100;
        total += extra;
    } else {
        exit 1;
    }
}

while (total % 10 != 0) { total++; }

exit total;)", 120);
}

TEST(module_programs, constant_in_a_module) {
    expect_exit_code("module m { const i32 limit = 4 * 5; }\nfunc get(i32 x = m::limit) -> i32 { return x + m::limit; }\nexit get();", 40);
}

TEST(module_programs, reference_to_a_constant_before_its_declaration) {
    expect_exit_code(R"(
func show(const ref i32 r) -> i32 { return r; }
func get() -> i32 { return show(limit) * 100 + limit; }
i32 early = get();
const i32 limit = 10;
exit early;)", 1010);
}
