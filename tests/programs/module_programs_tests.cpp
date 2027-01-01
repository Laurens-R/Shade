//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>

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

namespace {
    /// What the host was told, in order.
    std::string told_numbers;

    /// Runs a program that can call `tell`, which gives its number back. Both builds must end in the same way and tell the same.
    void expect_told(const std::string_view source, const std::string_view description, const std::string_view numbers) {
        SCOPED_TRACE(source);

        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            told_numbers.clear();
            EXPECT_EQ(describe_run("@external_host func tell(i32 a) -> i32; " + std::string(source), is_debug_build, {.add_host_functions = [](shade::runtime &runtime) {
                runtime.add_function<+[](const int32_t number) {
                    told_numbers += std::to_string(number) + " ";

                    return number;
                }>("tell");
            }}), description);
            EXPECT_EQ(told_numbers, numbers);
        }
    }
}

//a release build removes these variables, see /docs/compiler/optimizer.md#variables-of-modules-without-a-use
TEST(module_programs, variables_that_nothing_reads) {
    expect_told("i32 a = tell(1); func set(i32 n) { a = tell(n); } set(2); a = tell(3); exit 5;", "exit code 5", "1 2 3 ");
    expect_told("struct point { i32 x; i32 y = 4; } point p; p.x = tell(5); point[3] q; q[tell(1)].y = tell(6);", "exit code 0", "5 1 6 ");
    //only used to calculate another one
    expect_told("i32 a = tell(1); tell(9); i32 b = a + tell(2); tell(8); i32 c = b * tell(3); tell(7);", "exit code 0", "1 9 2 8 3 7 ");
    //the variables around it are still at the right place
    expect_told("u8 a = 1; i64 b = 2; u8 c = 3; f64 d = 4.0; i32 e = 5; func set() { b = 20; d = 40.0; a = 10; tell(0); } func get() -> i32 { return i32(a) + i32(c) * 2 + e; } set(); exit get();", "exit code 21", "0 ");
}

TEST(module_programs, errors_in_the_value_of_a_variable_that_nothing_reads) {
    expect_told("i32 a;\ntell(1);\na = 10 / (tell(1) - 1);\ntell(2);", "runtime error: main.shade:3: An integer is divided by zero.", "1 1 ");
    expect_told("i32[3] a;\na[tell(2)] = 1;\na[tell(3)] = 1;\ntell(4);", "runtime error: main.shade:3: The index is out of bounds.", "2 3 ");
    expect_told("struct node { i32 x; } ref node n; i32 a;\na = tell(1);\na = n.x;\ntell(2);", "runtime error: main.shade:3: A value that is null is used.", "1 ");
}

TEST(module_programs, variables_that_are_only_released) {
    expect_told("struct file { i32 id; destructor() { tell(id); } } owned ref file f := new file{ id = 1 }; f := new file{ id = 2 }; string s = string(tell(3)); file g = { id = 4 };", "exit code 0", "1 3 4 2 ");
}

//the variable itself is not read, but each use checks whether it has a value
TEST(module_programs, variable_without_a_value_that_nothing_reads) {
    constexpr std::string_view source = "struct box { i32 x; constructor(i32 n) { x = n; } }\nfunc set() { b.x = tell(2); }\ntell(1);\n";

    expect_told(std::string(source) + "box b = box(3); set(); exit 4;", "exit code 4", "1 2 ");
    EXPECT_EQ(describe_run("struct box { i32 x; constructor(i32 n) { x = n; } }\nfunc set() { b.x = 2; }\nset(); box b = box(3);", false), describe_run("struct box { i32 x; constructor(i32 n) { x = n; } }\nfunc set() { b.x = 2; }\nset(); box b = box(3);", true));
}
