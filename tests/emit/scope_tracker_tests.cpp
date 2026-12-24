//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(scope_tracker, variables_are_released_in_reverse_order) {
    expect_code("struct s { }\nfunc test() {\nowned ref s a;\nowned ref s b; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 1
    %3 = constant i64 16
    clear_memory %2, %3
    %4 = slot_address 1
    %5 = load address %4, 0
    call_runtime free_block, %5 at 0:4
    %6 = slot_address 0
    %7 = load address %6, 0
    call_runtime free_block, %7 at 0:3
    return
)");
}

TEST(scope_tracker, parameters_are_released_last) {
    expect_code("struct s { }\nfunc test(owned ref s a) {\nowned ref s b;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = constant i64 16
    clear_memory %3, %4
    %5 = slot_address 1
    %6 = load address %5, 0
    call_runtime free_block, %6 at 0:3
    %7 = slot_address 0
    %8 = load address %7, 0
    call_runtime free_block, %8 at 0:4
    return
)");
}

TEST(scope_tracker, result_is_calculated_before_the_release) {
    expect_code("struct s { i32 x; }\nfunc test() -> i32 {\nowned ref s a;\nreturn a.x; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = load address %2, 0
    check_null %3 at 0:4
    %4 = offset_address %3, 0
    %5 = load i32 %4, 0
    %6 = slot_address 0
    %7 = load address %6, 0
    call_runtime free_block, %7 at 0:3
    return %5
)");
}

TEST(scope_tracker, inner_block) {
    expect_code("struct s { } func first() { }\nfunc test() {\n{ owned ref s a; }\nfirst(); }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = load address %2, 0
    call_runtime free_block, %3 at 0:3
    call 0 at 0:4
    return
)");
}

TEST(scope_tracker, break_and_continue_release_the_blocks_that_they_leave) {
    expect_code("struct s { }\nfunc test(bool c) {\nowned ref s a;\nwhile (c) {\nowned ref s b;\nif (c) {\nowned ref s d;\nbreak; }\ncontinue; } }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 1
    %3 = constant i64 16
    clear_memory %2, %3
    jump block 1

  block 1:
    %4 = slot_address 0
    %5 = load bool %4, 0
    branch %5, block 2, block 3

  block 2:
    %6 = slot_address 2
    %7 = constant i64 16
    clear_memory %6, %7
    %8 = slot_address 0
    %9 = load bool %8, 0
    branch %9, block 4, block 5

  block 3:
    %18 = slot_address 1
    %19 = load address %18, 0
    call_runtime free_block, %19 at 0:3
    return

  block 4:
    %10 = slot_address 3
    %11 = constant i64 16
    clear_memory %10, %11
    %12 = slot_address 3
    %13 = load address %12, 0
    call_runtime free_block, %13 at 0:7
    %14 = slot_address 2
    %15 = load address %14, 0
    call_runtime free_block, %15 at 0:5
    jump block 3

  block 5:
    %16 = slot_address 2
    %17 = load address %16, 0
    call_runtime free_block, %17 at 0:5
    jump block 1
)");
}

TEST(scope_tracker, variable_of_a_for_is_released_after_the_loop) {
    expect_code("struct s { }\nfunc test(bool c) {\nfor (owned ref s a := null; c; c = false) { break; } }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 1
    %3 = constant address 0
    %4 = constant i64 0
    store address %2, 0, %3
    store i64 %2, 8, %4
    jump block 1

  block 1:
    %5 = slot_address 0
    %6 = load bool %5, 0
    branch %6, block 2, block 4

  block 2:
    jump block 4

  block 3:
    %7 = slot_address 0
    %8 = constant bool false
    store bool %7, 0, %8
    jump block 1

  block 4:
    %9 = slot_address 1
    %10 = load address %9, 0
    call_runtime free_block, %10 at 0:3
    return
)");
}

TEST(scope_tracker, variable_that_is_declared_later_is_not_released) {
    expect_code("struct s { }\nfunc test(bool c) {\nif (c) { return; }\nowned ref s a;\n}", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 0
    %3 = load bool %2, 0
    branch %3, block 1, block 2

  block 1:
    return

  block 2:
    %4 = slot_address 1
    %5 = constant i64 16
    clear_memory %4, %5
    %6 = slot_address 1
    %7 = load address %6, 0
    call_runtime free_block, %7 at 0:4
    return
)");
}

TEST(scope_tracker, exit_releases_nothing) {
    const auto code = emitted_source("struct s { } func test() { owned ref s a; exit 1; }").describe_code("test");

    EXPECT_FALSE(code.contains("call_runtime"));
}

TEST(scope_tracker, temporary_values_are_released_at_the_end_of_the_statement) {
    //the last one first, each with the line where it was made
    expect_code("struct file { destructor() { } } func make() -> file { return { }; } func create() -> owned ref file { return new file(); } func look(ref file f) -> bool { return true; }\nfunc test(bool c) {\nlook(\nmake()) == look(\ncreate());\nlook(null); }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 1
    call 1, %2 at 0:4
    %3 = constant i64 0
    %4 = call 3, %2, %3 at 0:3
    %5, %6 = call 2 at 0:5
    %7 = slot_address 2
    store address %7, 0, %5
    %8 = constant i64 0
    %9 = call 3, %5, %8 at 0:4
    %10 = equal bool %4, %9
    %11 = slot_address 2
    %12 = load address %11, 0
    %13 = function_address 6
    %14 = constant i64 1
    call 7, %12, %13, %14 at 0:5
    %15 = slot_address 1
    %16 = function_address 6
    %17 = constant i64 1
    call 8, %15, %16, %17 at 0:4
    %18 = constant address 0
    %19 = constant i64 0
    %20 = call 3, %18, %19 at 0:6
    return
)");
}

TEST(scope_tracker, condition_releases_its_values_before_the_body) {
    expect_code("struct file { destructor() { } } func make() -> file { return { }; } func create() -> owned ref file { return new file(); } func look(ref file f) -> bool { return true; }\nfunc test(bool c) {\nwhile (look(make())) {\nc = false; } }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    jump block 1

  block 1:
    %2 = slot_address 1
    call 1, %2 at 0:3
    %3 = constant i64 0
    %4 = call 3, %2, %3 at 0:3
    %5 = slot_address 1
    %6 = function_address 6
    %7 = constant i64 1
    call 7, %5, %6, %7 at 0:3
    branch %4, block 2, block 3

  block 2:
    %8 = slot_address 0
    %9 = constant bool false
    store bool %8, 0, %9
    jump block 1

  block 3:
    return
)");
}

TEST(scope_tracker, temporary_values_on_one_path) {
    //both get their first value at the start of the statement, before the branch
    expect_code("struct file { destructor() { } } func make() -> file { return { }; } func create() -> owned ref file { return new file(); } func look(ref file f) -> bool { return true; }\nfunc test(bool c) {\nc = c && look(make()) && look(create()); }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %18 = slot_address 3
    %19 = constant address 0
    store address %18, 0, %19
    %8 = slot_address 2
    %9 = constant bool false
    store bool %8, 0, %9
    %2 = slot_address 0
    %3 = slot_address 0
    %4 = load bool %3, 0
    %5 = constant bool false
    branch %4, block 1, block 2(%5)

  block 1:
    %7 = slot_address 1
    call 1, %7 at 0:3
    %10 = slot_address 2
    %11 = constant bool true
    store bool %10, 0, %11
    %12 = constant i64 0
    %13 = call 3, %7, %12 at 0:3
    jump block 2(%13)

  block 2 (%6: bool):
    %14 = constant bool false
    branch %6, block 3, block 4(%14)

  block 3:
    %16, %17 = call 2 at 0:3
    %20 = slot_address 3
    store address %20, 0, %16
    %21 = constant i64 0
    %22 = call 3, %16, %21 at 0:3
    jump block 4(%22)

  block 4 (%15: bool):
    store bool %2, 0, %15
    %23 = slot_address 3
    %24 = load address %23, 0
    %25 = function_address 6
    %26 = constant i64 1
    call 7, %24, %25, %26 at 0:3
    %27 = slot_address 2
    %28 = load bool %27, 0
    branch %28, block 5, block 6

  block 5:
    %29 = slot_address 1
    %30 = function_address 6
    %31 = constant i64 1
    call 8, %29, %30, %31 at 0:3
    jump block 6

  block 6:
    return
)");
}

TEST(scope_tracker, new_value_of_a_reference_belongs_to_the_block) {
    expect_code("struct file { destructor() { } } func make() -> file { return { }; } func create() -> owned ref file { return new file(); } func look(ref file f) -> bool { return true; }\nfunc test(bool c) {\nref file f := make();\nlook(f);\n}", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 2
    call 1, %3 at 0:3
    %4 = constant i64 0
    store address %2, 0, %3
    store i64 %2, 8, %4
    %5 = slot_address 1
    %6 = load address %5, 0
    %7 = constant i64 0
    %8 = call 3, %6, %7 at 0:4
    %9 = slot_address 2
    %10 = function_address 6
    %11 = constant i64 1
    call 7, %9, %10, %11 at 0:3
    return
)");
}

TEST(scope_tracker, result_is_calculated_before_the_release_of_temporary_values) {
    //the temporary value first, and then the variable of the block
    expect_code("struct file { i32 id; destructor() { } } func make() -> file { return { id = 1 }; }\nfunc test() -> i32 {\nfile f;\nreturn make().id; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 4
    clear_memory %0, %1
    %2 = slot_address 1
    call 1, %2 at 0:4
    %3 = offset_address %2, 0
    %4 = load i32 %3, 0
    %5 = slot_address 1
    %6 = function_address 4
    %7 = constant i64 1
    call 5, %5, %6, %7 at 0:4
    %8 = slot_address 0
    %9 = function_address 4
    %10 = constant i64 1
    call 5, %8, %9, %10 at 0:3
    return %4
)");
}

TEST(scope_tracker, default_value_that_each_pass_makes_again) {
    //the parameter itself refers to the new value, so each pass releases it. A list in a default value cannot contain such a reference.
    constexpr std::string_view source = "struct file { i32 id; destructor() { } } func see(const ref file f := { id = 1 }) -> bool { return f.id < 3; } func all(const file[] f := { { id = 1 } }) -> bool { return true; } func one(const ref file f := true ? file { id = 1 } : file { id = 2 }) -> bool { return true; } struct holder { constructor(const ref file f := { id = 1 }, const file[] g := { { id = 1 } }) { } } struct outer { holder h; } func look(outer o) -> bool { return true; } ";

    for (const auto *const code : {"func test() { while (see() && all() && one()) { } }", "func test() { for (i32 i = 0; see(); all()) { } }", "while (see()) { }", "func test() { holder[2] a; }", "func test(i32 n) { owned holder[] a := holder[n]; }", "func test() { while (look(outer())) { } }", "holder[2] a;"}) {
        EXPECT_NO_THROW(emitted_source(std::string(source) + code)) << code;
    }
}

TEST(scope_tracker, code_that_runs_several_times_with_new_values) {
    //every source has an error, or keeps nothing until the end of the block
    constexpr std::string_view common = "struct file { i32 id; destructor() { } } struct viewer { const ref file f; } struct number { const ref i32 n; } struct cell<T> { const ref T v; } func make() -> file { return { id = 1 }; } func create() -> owned ref file { return null; } func pair() -> file[2] { return { { id = 1 }, { id = 2 } }; } func table() -> owned i32[2][] { return { null, null }; } func rows() -> owned i32[][] { return null; } func refs() -> owned ref i32[2] { return { null, null }; } struct numbers { const i32[] n; } struct address { ptr file p; } struct list { viewer[2] v; } func files() -> owned file[] { return null; } func see(viewer v) -> bool { return true; } func sum(numbers v) -> bool { return true; } func raw(address v) -> bool { return true; } func deep(list v) -> bool { return true; } func many(const viewer[] v) -> bool { return true; } func count(number v) -> bool { return true; } func get<T>(cell<T> v) -> bool { return true; } func look(const ref viewer v) -> bool { return true; } func all(const ref viewer[2] v) -> bool { return true; } func move(file f) -> bool { return true; } struct big { const ref i64 n; } func wide(big v) -> bool { return true; } func one(const ref file f) -> bool { return true; } func first(const file[] f) -> bool { return true; } struct holder { file f; constructor(const ref file g) { f = make(); } func ok() -> bool { return true; } }\n";

    const auto is_refused = [common](const std::string_view code) {
        analyzed_source source{shade::cstring(std::string(common) + std::string(code))};

        if (!source.describe_errors().empty()) {
            return true;
        }

        EXPECT_NO_THROW(shade::bytecode_emitter::emit(source.context.get_program_structure())) << code;

        return false;
    };

    for (const auto *const condition : {"see({ f := pair()[0] })", "count({ n := pair()[0].id })", "count({ n := table()[0][1] })", "count({ n := rows()[0][1] })", "count({ n := refs()[0] })", "count({ n := create().id })", "get(cell<file> { v := make() })", "look(new { f := make() })", "look(viewer { f := make() })", "all({ { f := make() }, { f := make() } })", "count({ n := (c ? make() : make()).id })", "see(c ? viewer { f := make() } : viewer { f := make() })", "count({ n := c ? make().id : 5 })", "see({ f := files()[0] })", "see({ f := (c ? pair() : pair())[1] })", "see({ f := holder(make()).f })", "sum({ n := rows()[0] })", "sum({ n := table()[0] })", "sum({ n := refs() })", "raw({ p := make() })", "deep({ v = { { f := make() }, { f := make() } } })", "many({ { f := make() } })", "holder(viewer { f := make() }.f).ok()", "c && (c || see({ f := make() }))", "!see({ f := make() }) == c", "count({ n := i32(make().id) }) && see({ f := make() })"}) {
        EXPECT_TRUE(is_refused(std::format("func test(bool c) {{ while ({}) {{ }} }}", condition))) << condition;
        EXPECT_TRUE(is_refused(std::format("func test(bool c) {{ for (i32 i = 0; {}; ++i) {{ }} }}", condition))) << condition;
        EXPECT_TRUE(is_refused(std::format("func test(bool c) {{ for (i32 i = 0; i < 3; {}) {{ }} }}", condition))) << condition;
        EXPECT_TRUE(is_refused(std::format("bool c; while ({}) {{ }}", condition))) << condition;
    }

    for (const auto *const condition : {"look(viewer { f := g })", "move(make())", "holder(make()).ok()", "count({ n := 5 })", "count({ n := make().id + 1 })", "rows()[length(rows())][0] == make().id", "count({ n := i32(make().id) })", "count({ n := -make().id })", "wide({ n := make().id })", "sum({ n := null })", "see({ f := g.id == 1 ? g : null })", "holder(make()).f.id == holder(g).f.id", "one(make().id == 1 ? file { id = 1 } : file { id = 2 })", "length(files()) == length(rows()[0])", "first(files())", "first({ make(), { id = 1 } })"}) {
        EXPECT_FALSE(is_refused(std::format("func test(ref file g) {{ while ({}) {{ }} }}", condition))) << condition;
        EXPECT_FALSE(is_refused(std::format("file h; ref file g := h; while ({}) {{ }}", condition))) << condition;
    }

    for (const auto *const statement : {"viewer[2] a = { { f := make() }, { f := make() } };", "owned viewer[] a := { { f := make() } };", "foreach (viewer v in { { f := make() }, { f := make() } }) { viewer w = { f := make() }; }", "foreach (ref file f in pair()) { ref file h := make(); }", "owned viewer[][] a := viewer[n][n];", "viewer[2][3] a;", "while (true) { see({ f := make() }); }", "for (viewer v = { f := make() }; n < 3; ++n) { }", "for (i32 i = 0; i < 3; look(viewer { f := null })) { ++i; }", "for (i32 i = 0; i < 3; first({ make() })) { ++i; }", "for (i32 i = 0; i < 3; one(make())) { ++i; }", "while (n < 3) { if (see({ f := make() }) && count({ n := make().id })) { ++n; } else if (see({ f := make() })) { ++n; } }", "foreach (viewer v in viewer[n]) { }"}) {
        EXPECT_FALSE(is_refused(std::format("func test(i32 n) {{ {} }}", statement))) << statement;
        EXPECT_FALSE(is_refused(std::format("i32 n = 2; {}", statement))) << statement;
    }

    EXPECT_TRUE(is_refused("func test<T>(T a) { while (get(cell<T> { v := T { id = 1 } })) { } } func main() { test(make()); }"));
}

TEST(scope_tracker, value_that_contains_only_the_address_is_temporary) {
    //the object that `f` refers to is somewhere else, so nothing has to keep the holder
    constexpr std::string_view source = "struct file { i32 id; } struct holder { ref file f; destructor() { } } struct viewer { const ref file f; } func make() -> holder { return { f := null }; } func see(viewer v) -> bool { return true; } ";

    EXPECT_EQ(emitted_source(std::string(source) + "func test() { while (see({ f := make().f })) { } }").describe_errors(), "");
    EXPECT_EQ(emitted_source(std::string(source) + "func test() { while (see({ f := make().f }) && see({ f := make().f })) { } }").describe_errors(), "");
    EXPECT_EQ(emitted_source(std::string(source) + "while (see({ f := make().f })) { }").describe_errors(), "");
}

TEST(scope_tracker, new_values_of_module_level_statements) {
    //neither value is on the stack of the start function
    const emitted_source source("struct point { i32 x; } struct file { destructor() { } } bool c;\nref point a := { x = 1 };\nref file b := c ? file { } : file { };");

    EXPECT_EQ(source.describe(), R"(function 1 "" ()

  block 0:
    %0 = variable_address 0
    %1 = constant bool false
    store bool %0, 0, %1
    %2 = variable_address 1
    %3 = variable_address 3
    %4 = offset_address %3, 0
    %5 = constant i32 1
    store i32 %4, 0, %5
    %6 = constant i64 4
    store address %2, 0, %3
    store i64 %2, 8, %6
    %7 = variable_address 2
    %8 = variable_address 0
    %9 = load bool %8, 0
    branch %9, block 1, block 2

  block 1:
    %11 = variable_address 4
    %12 = variable_address 5
    %13 = constant bool true
    store bool %12, 0, %13
    jump block 3(%11)

  block 2:
    %14 = variable_address 6
    %15 = variable_address 7
    %16 = constant bool true
    store bool %15, 0, %16
    jump block 3(%14)

  block 3 (%10: address):
    %17 = constant i64 0
    store address %7, 0, %10
    store i64 %7, 8, %17
    return
)");
    EXPECT_EQ(source.describe("release variables of modules"), R"(function 2 "release variables of modules" ()

  block 0:
    %0 = variable_address 7
    %1 = load bool %0, 0
    branch %1, block 1, block 2

  block 1:
    %2 = variable_address 6
    %3 = function_address 3
    %4 = constant i64 1
    call 4, %2, %3, %4 at 0:3
    jump block 2

  block 2:
    %5 = variable_address 5
    %6 = load bool %5, 0
    branch %6, block 3, block 4

  block 3:
    %7 = variable_address 4
    %8 = function_address 3
    %9 = constant i64 1
    call 4, %7, %8, %9 at 0:3
    jump block 4

  block 4:
    return
)");
}
