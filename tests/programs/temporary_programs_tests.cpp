//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `order` gets a digit for each destructor that runs, in the order in which they run. `look` adds the number of the file that it receives.
    constexpr std::string_view common = R"(
i32 order;
func add(i32 id) { order = order * 10 + id; }
struct file {
    i32 id;
    constructor(i32 i) { id = i; }
    destructor() { add(id); }
    func get() -> i32 { return id; }
    func self() -> ref file { return this; }
    func plus(ref file other) -> i32 { return id + other.id; }
}
struct holder { owned ref file f; }
struct pair { file[2] files; i32[2] numbers; }
struct viewer { ref file f; }
func make(i32 id) -> file { return file(id); }
func create(i32 id) -> owned ref file { return new file(id); }
func make_holder(i32 id) -> holder { return { f := new file(id) }; }
func make_pair() -> pair { return { files = { file(1), file(2) }, numbers = { 3, 4 } }; }
func make_files() -> file[3] { return { file(1), file(2), file(3) }; }
func look(ref file f) -> i32 { add(f.id); return f.id; }
func first(const ref file a, const ref file b, i32 n) -> i32 { return a.id; }
func second(ref file a, ref file b) -> ref file { return b; }
)";

    /// Runs the declarations and then `test`. The value of `order` afterwards becomes the exit code. No block may be left.
    void expect_order(const std::string_view source, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        expect_all_released(std::string(common) + std::string(source) + "\ntest();\nexit order;", code, memory_limit);
    }

    void expect_order_of_statements(const std::string_view statements, const int32_t code) {
        expect_order("func test() { " + std::string(statements) + " }", code);
    }
}

TEST(temporary_programs, unused_results) {
    expect_order_of_statements("file(1); add(5); make(2); add(6); create(3); add(7); make_files();", 152637321);
    expect_order_of_statements("make_holder(4); add(5); file(3).self(); add(6); second(create(1), make(2)); add(7);", 4536217);
    expect_order_of_statements("bool c = order == 0; c ? create(5) : create(6); add(1); c ? null : create(7); add(2);", 512);
}

TEST(temporary_programs, fields_and_methods) {
    expect_order_of_statements("i32 x = make(1).id + create(2).id; add(x); i32 y = file(4).get() + create(5).get(); add(y);", 213549);
    expect_order_of_statements("add(make_holder(3).f.id); add(make_pair().files[1].id); add(make_pair().numbers[0]);", 33221321);
    expect_order_of_statements("add(make(1).plus(create(2))); add(create(3).self().self().id);", 32133);
    expect_order_of_statements("u64 x = lengthof(make_files()); add(i32(x));", 3213);
}

TEST(temporary_programs, reference_parameters) {
    expect_order_of_statements("look(file(1)); look(make(2)); look(create(3)); look(new file(4)); look(make_holder(5).f);", 1122334455);
    expect_order_of_statements("look(second(file(1), create(2)));", 221);
    expect_order_of_statements("add(first(file(1), create(2), first(make(3), new file(4), 0)));", 14321);
    //a parameter that owns its value releases it itself
    expect_order("func take(file a, owned ref file b, ref file c) { add(9); } func test() { take(make(1), create(2), create(3)); add(8); }", 92138);
}

TEST(temporary_programs, borrowed_until_the_end_of_the_statement) {
    expect_order_of_statements("i32 x = second(create(1), create(2)).id + look(file(3)) + second(file(4), make(5)).self().id; add(x - 3);", 3543217);
    expect_order("func inner(ref holder h) -> ref file { return h.f; } func test() { add(inner(make_holder(4)).id + look(inner(new { f := new file(3) }))); }", 3734);
}

TEST(temporary_programs, reference_to_a_new_value) {
    expect_order_of_statements("{ ref file f := file(1); file g = file(2); f.id += 2; add(5); } add(6);", 5236);
    expect_order_of_statements("{ const ref holder h := { f := new file(1) }; ref file g := make(2); add(5); add(h.f.id); } add(6);", 51216);
    //only the new value itself is kept
    expect_order_of_statements("ref file f := file(create(3).id + 1); add(5);", 354);
    expect_order_of_statements("for (i32 i = 1; i < 4; ++i) { ref file f := file(i); if (i == 2) { continue; } add(7); }", 71273);
    expect_order_of_statements("ref file f; { f := file(1); add(f.id); } add(5); f := make(2); add(6); f := file(3); add(7);", 1156732);
    expect_order_of_statements("viewer v = { f := file(1) }; look(v.f); add(5);", 151);
    expect_order_of_statements("for (ref file f := file(1); f.id < 3; f.id++) { add(5); } add(6);", 5536);
    expect_order_of_statements("ptr file p := file(1); add(p.id); add(5);", 151);
}

TEST(temporary_programs, reference_to_a_part_of_a_new_value) {
    expect_order_of_statements("const ref i32 x := file(3).id; add(5); add(x);", 533);
    expect_order_of_statements("const ref i32 x := create(4).id; add(5); add(x);", 544);
    expect_order_of_statements("const ref file f := make_pair().files[0]; add(5); add(f.id);", 5121);
}

TEST(temporary_programs, reference_to_a_value_on_one_path) {
    constexpr std::string_view source = "func use(bool c) { file a = file(3); const ref file f := c ? file(1) : make(2); add(5); add(f.id); }\n";

    expect_order(std::string(source) + "func test() { use(true); }", 5113);
    expect_order(std::string(source) + "func test() { use(false); }", 5223);
}

TEST(temporary_programs, conditions) {
    expect_order_of_statements("if (make(1).id == 1) { add(5); } add(6);", 156);
    expect_order_of_statements("if (make(1).id == 2) { add(5); } else if (create(2).id == 2 && look(file(3)) == 3) { add(6); } else { add(7); }", 13326);
    expect_order_of_statements("i32 i = 0; while (make(i + 1).id < 3) { add(7); ++i; } add(8);", 172738);
    expect_order_of_statements("for (i32 i = create(9).id; make(i).id > 7; i -= create(1).id) { if (i == 8) { continue; } add(5); }", 9951817);
    expect_order_of_statements("if (create(1)) { add(5); } if (!create(2)) { add(6); } if (create(3) :== null) { add(7); } if (create(4) !== create(5)) { add(8); }", 1523548);
}

TEST(temporary_programs, condition_with_values_on_one_path) {
    expect_order_of_statements("for (i32 i = 1; i < 4 && (i == 2 || create(i).id > 0); ++i) { add(5); }", 15535);
    expect_order_of_statements("i32 i = 1; while (i < 4 && (i == 2 ? file(6) : make(i)).id > 0) { ++i; if (i == 3) { continue; } add(5); }", 15635);
}

TEST(temporary_programs, leaving_a_loop_with_a_condition) {
    expect_order_of_statements("i32 i = 1; while (create(i).id < 9) { if (i == 3) { break; } ++i; if (i == 2) { continue; } add(7); } add(8);", 12738);
    expect_order_of_statements("for (i32 i = 1; make(i).id < 9; ++i) { continue; } add(0);", 1234567890);
    expect_order_of_statements("while (create(1).id == 1) { file a = file(2); while (make(3).id == 3) { ref file b := file(4); break; } return; }", 1342);
}

TEST(temporary_programs, memory_does_not_grow_in_a_loop) {
    constexpr std::string_view source = R"(
struct point { i64 x; }
func make(i64 x) -> owned ref point { return new { x = x }; }
func get(ref point p) -> i64 { return p.x; }
func test() -> i32 {
    i64 i = 0;
    while (make(i).x < 100000 && get(make(i)) < get(new { x = 200000 })) {
        ++i;
        if (i % 3 == 0) { continue; }
        make(i);
        bool b = i % 2 == 0 && get(make(i)) == 5 || i % 5 == 0 && make(i).x == 6;
    }
    for (i64 k = 0; get(make(k)) < 1000; k += make(1).x) { if (k == 900) { break; } }
    return i32(i / 1000);
}
exit test();)";

    expect_all_released(source, 100, 24);
}

TEST(temporary_programs, logical_operators) {
    constexpr std::string_view source = "func test_with(bool c) { bool a = c && create(1).id == 1; add(5); bool b = c || make(2).id == 2; add(6); bool d = c && look(file(3)) == 3 || look(new file(4)) == 4; }\n";

    expect_order(std::string(source) + "func test() { test_with(true); }", 15633);
    expect_order(std::string(source) + "func test() { test_with(false); }", 52644);
    expect_order_of_statements("bool r = create(1).id == 1 && create(2).id == 2 && make(3).id == 9 || make(4).id == 4;", 4321);
    expect_order_of_statements("bool r = create(1).id == 9 && create(2).id == 2 && make(3).id == 9 || make(4).id == 4;", 41);
    //the flag starts again in each pass
    expect_order_of_statements("for (i32 i = 0; i < 4; ++i) { bool b = i % 2 == 0 && make(i + 1).id > 0; bool d = i % 2 == 0 && create(i + 2).id > 0; add(6); }", 12663466);
}

TEST(temporary_programs, conditional_expressions) {
    constexpr std::string_view source = R"(
func test_with(bool c) {
    add((c ? file(1) : make(2)).id);
    look(c ? create(3) : new file(4));
    if ((c ? null : create(5)) :== null) { add(6); }
    i32 x = c ? make(7).id : create(8).id + (c ? 0 : make(9).id);
}
)";

    expect_order(std::string(source) + "func test() { test_with(true); }", 113367);
    expect_order(std::string(source) + "func test() { test_with(false); }", 2244598);
}

TEST(temporary_programs, lists_with_temporary_values) {
    expect_order_of_statements("holder h = { f := new file(create(2).id + 1) }; add(5);", 253);
    expect_order_of_statements("file[2] a = { file(make(3).id - 2), file(create(4).id - 2) }; add(5);", 43521);
    //the elements are references that are stored, so what they refer to exists until the end of the block
    expect_order("func count(const ref holder[2] h) -> i32 { add(h[1].f.id); return 0; } func test() { count({ { f := new file(1) }, make_holder(2) }); add(5); }", 2521);
    expect_order("func take(holder h) { add(9); } func test() { take({ f <- create(1) }); }", 91);
}

TEST(temporary_programs, results) {
    expect_order("func get() -> i32 { file a = file(1); return create(2).id + make(3).id + order; } func test() { add(get()); }", 3215);
    expect_order("func get() -> file { ref file a := file(1); return file(create(2).id + 1); } func test() { file f = get(); add(5); }", 2153);
    expect_order("func get(bool c) -> i32 { return c && look(create(1)) == 1 ? make(2).id : look(file(3)); } func test() { add(get(true)); add(get(false)); }", 1212333);
    expect_order("func get() -> owned ref file { return new file(make(2).id + 1); } func test() { owned ref file f <- get(); add(5); }", 253);
    expect_order("func get() -> i32 { for (i32 i = 1; make(i).id < 5; ++i) { ref file f := file(i + 5); if (i == 2) { return look(create(9)); } } return 0; } func test() { get(); }", 162997);
}

TEST(temporary_programs, assignments) {
    expect_order_of_statements("file a = file(1); a = file(make(2).id + 1); add(5);", 1253);
    expect_order_of_statements("owned ref file a := new file(1); a := new file(create(2).id + a.id); add(5);", 1253);
    expect_order_of_statements("i32 x = 1; x += make(2).id; x = x + create(3).id; add(x);", 236);
    expect_order_of_statements("i32[3] a; a[make(1).id] = create(2).id; add(a[1]);", 212);
    expect_order_of_statements("bool c = order == 0; owned ref file a := new file(1); a := c ? new file(make(2).id + 1) : null; add(5);", 1253);
    //what is moved out of a temporary value is not released with it
    expect_order_of_statements("owned ref file f <- make_holder(3).f; add(5);", 53);
    expect_order("struct point { i32 x; } func get() -> owned ref point { return new { x = 4 }; } func test() { point p = get(); p = get(); add(p.x); }", 4, 8);
}

TEST(temporary_programs, foreach_loops) {
    expect_order_of_statements("foreach (ref file f in make_files()) { if (f.id == 2) { continue; } add(f.id); } add(5);", 133215);
    expect_order_of_statements("foreach (ref file f in make_files()) { if (f.id == 2) { break; } add(f.id); } add(5);", 13215);
    expect_order_of_statements("foreach (ref file f in make_files()) { file g = file(5); if (f.id == 2) { return; } }", 55321);
    expect_order_of_statements("foreach (i32 n in make_pair().numbers) { add(n); }", 3421);
}

TEST(temporary_programs, exit_releases_nothing) {
    expect_run(std::string(common) + "func test() { exit create(3).id + make(4).id; } test();", "exit code 7, and 1 blocks are left", {.is_all_released_before_exit = true});
    expect_run(std::string(common) + "exit look(create(3)) + order;", "exit code 6, and 1 blocks are left", {.is_all_released_before_exit = true});
}

TEST(temporary_programs, runtime_error_with_temporary_values) {
    expect_runtime_error("i32 zero;\nstruct s { i32 x; destructor() { exit 1; } }\nfunc get(ref s a) -> i32 {\nreturn 1 / zero; }\nfunc main() { get(new s()); }", "main.shade:4: An integer is divided by zero.");
    expect_runtime_error("i32 zero;\nstruct s { i32 x; destructor() {\nx = 1 / zero; } }\nfunc main() { s { x = 1 }; }", "main.shade:3: An integer is divided by zero.");
}

TEST(temporary_programs, module_level_statements) {
    expect_all_released(std::string(common) + "add(create(1).id); look(make(2)); if (create(3).id == 3) { add(4); } i32 x = make(5).id; { ref file f := file(6); add(7); } exit order;", 112234576);
}

TEST(temporary_programs, default_values) {
    constexpr std::string_view source = R"(
struct part { destructor() { add(1); } }
struct counter { i32 x = 2; constructor(const ref part p := { }) { } }
struct outer { counter a; counter b; }
func show(const ref part p := { }) { add(3); }
)";

    expect_order(std::string(source) + "func test() { show(); show(); }", 3131);
    expect_order(std::string(source) + "func test() { counter a; add(5); outer b; add(6); }", 15116);
    //each element is made in a pass of its own
    expect_order(std::string(source) + "func test() { counter[3] a; add(5); }", 1115);
    expect_order(std::string(source) + "func test() { owned ref outer a := new outer(); add(5); }", 115);
    expect_order(std::string(source) + "func test() { owned ref outer a := new outer(); add(a :== null ? 6 : 7); }", 6, 8);
}

TEST(temporary_programs, no_memory_for_the_owner_of_the_arguments) {
    //the arguments are released at the end of the statement, together with the other temporary values
    constexpr std::string_view source = R"(
struct large { i64[8] numbers; owned ref file c; constructor(file a, const ref file b, owned ref file d) { c <- d; add(9); } }
func check(ref large l) -> i32 { add(l :== null ? 7 : 8); return 0; }
func test_with(bool c) { check(new large(file(1), make(2), new file(3))); add(5); check(c ? new large(file(4), file(5), null) : null); add(6); }
)";

    expect_order(std::string(source) + "func test() { test_with(true); }", 732157546, 40);
    expect_order(std::string(source) + "func test() { test_with(false); }", 7321576, 40);
    expect_order(std::string(source) + "func test() { check(new large(file(1), make(2), new file(3))); }", 91832);
}

TEST(temporary_programs, no_memory_for_the_owner_of_a_list) {
    //the values are released in the reverse order of the source, and not of the fields
    constexpr std::string_view source = R"(
struct large { i64[8] numbers; file a; owned ref file b; i32 c; destructor() { add(9); } }
func check(ref large l) { add(l :== null ? 7 : 8); }
func test() { check(new { numbers = { 0, 0, 0, 0, 0, 0, 0, 0 }, b := new file(1), c = look(file(2)), a = file(3) }); add(5); }
)";

    expect_order(source, 273215, 40);
    expect_order(source, 2891325);
}

TEST(temporary_programs, recursive_calls) {
    expect_order("func fall(i32 n) -> i32 { return n == 0 ? 0 : look(create(n)) + fall(make(n).id - 1); } func test() { add(fall(2)); }", 2111223);
}
