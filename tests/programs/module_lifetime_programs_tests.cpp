//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "added_numbers.hpp"
#include "run_source.hpp"

namespace {
    void expect_compile_error(const std::string_view source, const std::string_view error) {
        const auto description = describe_run(std::string(common) + std::string(source), true);
        EXPECT_TRUE(description.starts_with("compile errors:") && description.contains(error)) << source << "\n" << description;
    }
}

TEST(module_lifetime_programs, reverse_order_of_the_declarations) {
    expect_end("file a = file(1); owned ref file b := new file(2); file[2] c = { file(3), file(4) }; owned file[] d := { file(5), file(6) }; box e = { f := new file(7) }; add(0); func main() { add(9); }", "0 9 | 7 6 5 4 3 2 1 ");
    expect_end("owned ref file a; owned file[] b; box c; box[2] d; owned i32[] e;", "| ");
    expect_end("owned i32[] a := { 1, 2 }; owned i32[][] b := { { 1 }, null }; owned ref file[2] c = { new file(1), new file(2) }; owned ref file[] d := { new file(3), null, new file(4) };", "| 4 3 2 1 ");
}

TEST(module_lifetime_programs, several_modules) {
    expect_end("file a = file(1); module m { file b = file(2); module n { owned ref file c := new file(3); } file d = file(4); } file e = file(5); module m { file f = file(6); }", "| 6 5 4 3 2 1 ");
}

TEST(module_lifetime_programs, variables_in_blocks) {
    expect_end("file a = file(1); { file b = file(2); add(0); } if (a.id == 1) { owned ref file c := new file(3); } for (i32 i = 4; i < 6; ++i) { file d = file(i); ref file e := file(i + 10); } add(9);", "0 2 3 14 4 15 5 9 | 1 ");
}

TEST(module_lifetime_programs, exit_and_errors_release_nothing) {
    expect_end("file a = file(1); func main() { file b = file(2); exit 3; }", "| ");
    expect_end("file a = file(1); exit;", "| ");
    expect_end("owned ref file a := new file(1); owned ref file b; func main() {\nb.id = 1; }", "main.shade:3: A value that is null is used. | ");
}

TEST(module_lifetime_programs, function_replaces_a_variable_before_its_declaration) {
    //the condition hides from the compiler that the variable is used
    constexpr std::string_view source = "bool c = true; func set(i32 n) { if (c) { a := new file(n); } } set(1); set(2); add(0); ";

    expect_end(std::string(source) + "owned ref file a := new file(3); add(9); set(4);", "1 0 2 9 3 | 4 ");
    expect_end(std::string(source) + "owned ref file a; add(9); set(4);", "1 0 2 9 | 4 ");
    expect_end(std::string(source) + "owned ref file a := null; add(9);", "1 0 2 9 | ");
    expect_end(std::string(source) + "owned ref file a <- create(3); add(9);", "1 0 2 9 | 3 ");
    expect_end(std::string(source) + "file b = file(8); owned ref file a := c ? new file(3) : null; add(9);", "1 0 2 9 | 3 8 ");
    expect_end("bool c = true; func set(i32 n) { if (c) { a := { file(n), file(n + 1) }; } } set(1); add(0); owned file[] a := { file(3) }; add(9); set(4);", "0 2 1 9 3 | 5 4 ");
    expect_end("bool c = true; func set() { if (c) { a := i32[3]; a[0] = 7; } } set(); owned i32[] a := i32[2]; add(i32(lengthof(a))); set(); add(a[0]);", "2 7 | ");
}

TEST(module_lifetime_programs, function_replaces_an_owned_field_before_the_declaration) {
    constexpr std::string_view source = "bool c = true; func set(i32 n) { if (c) { a.f := new file(n); } } set(1); add(0); ";

    expect_end(std::string(source) + "box a = { f := new file(3) }; add(9); set(4);", "0 1 9 3 | 4 ");
    expect_end(std::string(source) + "box a; add(9); set(4);", "0 1 9 | 4 ");
    expect_end("bool c = true; box b = { f := new file(3) }; func set(i32 n) { if (c) { a.f := new file(n); } } set(1); add(0); box a <- b; add(9);", "0 1 9 | 3 ");
    expect_end("bool c = true; func set(i32 n) { if (c) { a[1].f := new file(n); } } set(1); add(0); box[2] a = { { f := new file(3) }, { f := new file(4) } }; add(9);", "0 1 9 | 4 3 ");
}

TEST(module_lifetime_programs, default_value_with_an_object_before_the_declaration) {
    constexpr std::string_view source = "struct part { i32 id = 1; destructor() { add(id); } } struct whole { i32 x = 5; owned part[] p := { { id = 2 } }; } bool c = true; ";

    expect_end(std::string(source) + "func see() { if (c) { add(a.x + a.p[0].id); } } see(); whole a = { x = 6, p := { { id = 3 } } }; see();", "7 2 9 | 3 ");
    expect_end(std::string(source) + "whole a = { x = 6, p := { { id = 3 } } };", "| 3 ");
}

TEST(module_lifetime_programs, destructor_before_the_declaration_is_an_error) {
    constexpr std::string_view error = "main.shade:3: A module variable is used before it has a value. | ";

    expect_end("struct s { i32 x; destructor() { add(x); } } bool c = true; func use() { if (c) {\na.x = 1; } } use(); s a = { x = 2 };", error);
    expect_end("struct s { i32 x; destructor() { add(x); } } struct t { s[2] list; } bool c = true; func use() { if (c) {\na.list[0].x = 1; } } use(); t a;", error);
    expect_end("bool c = true; func use() { if (c) {\na = file(1); } } use(); file a = file(2);", error);
    //what is only owned does not count
    expect_end("struct s { i32 x; destructor() { add(x); } } struct t { i32 y; owned ref s o; } bool c = true; func use() { if (c) { a.y = 1; } } use(); t a = { y = 2, o := new { x = 3 } }; add(a.y);", "2 | 3 ");
    expect_end("struct s { i32 x; destructor() { add(x); } } bool c = true; func use() { if (c) { a.x += 1; } } s a = { x = 2 }; use();", "| 3 ");
}

TEST(module_lifetime_programs, replacing) {
    expect_end("file a = file(1); a = file(2); add(0); func set() { a = file(3); } set(); func main() { a = file(4); }", "1 0 2 3 | 4 ");
    expect_end("owned ref file a := new file(1); a := new file(2); a := null; a <- create(3); file b = file(4); b <- make(5); func main() { a := null; }", "1 2 4 3 | 5 ");
    expect_end("file[2] a = { file(1), file(2) }; a = { file(3), file(4) }; owned file[] b := { file(5) }; b := { file(6), file(7) }; b[0] = file(8);", "2 1 5 6 | 7 8 4 3 ");
}

TEST(module_lifetime_programs, move_in_a_function) {
    expect_end("owned ref file a := new file(1); func take(bool c) { if (c) { owned ref file b <- a; add(0); } } take(false); take(true); take(true); add(a :== null ? 7 : 8);", "0 1 0 7 | ");
    expect_end("struct s { i32 x; constructor() { x = 5; } destructor() { add(x); } } s a = s(); a.x = 1; func take(bool c) { if (c) { s b <- a; add(0); } } take(false); take(true); add(9);", "0 1 9 | 5 ");
    expect_end("owned file[] a := { file(1) }; func take() -> owned file[] { owned file[] b <- a; return b; } func main() { owned file[] b <- take(); add(0); }", "0 1 | ");
}

TEST(module_lifetime_programs, move_in_a_module_level_statement_on_one_path) {
    for (const bool is_moved : {true, false}) {
        SCOPED_TRACE(is_moved);
        const std::string condition = std::format("bool c = {}; ", is_moved);

        //a type without a zero value has a flag
        expect_end(condition + "file a = file(1); file b = file(2); if (c) { file d <- a; add(0); } add(9);", is_moved ? "0 1 9 | 2 " : "9 | 2 1 ");
        expect_end(condition + "file a = file(1); if (c) { file d <- a; } a = file(3); add(9);", "1 9 | 3 ");
        expect_end(condition + "file a = file(1); file b = file(2); file d <- c ? a : b; add(9);", is_moved ? "9 | 1 2 " : "9 | 2 1 ");
        //every other one has its zero value
        expect_end(condition + "owned ref file a := new file(1); if (c) { owned ref file d <- a; add(0); } add(9);", is_moved ? "0 1 9 | " : "9 | 1 ");
        expect_end(condition + "owned ref file a := new file(1); func see() { add(a :== null ? 7 : 8); } if (c) { owned ref file d <- a; } see();", is_moved ? "1 7 | " : "8 | 1 ");
        expect_end(condition + "node a = { id = 1, next := null }; if (c) { node d <- a; } add(9);", is_moved ? "1 9 | 0 " : "9 | 1 ");
    }

    expect_end("file a = file(1); for (i32 i = 2; i < 4; ++i) { file b <- a; a = file(i); }", "1 2 | 3 ");
    expect_end("file a = file(1); file b <- a;", "| 1 ");
    expect_end("file a = file(1); take(<- a);", "1 | ");
}

TEST(module_lifetime_programs, new_value_of_a_reference_exists_until_the_end) {
    expect_end("file a = file(1); ref file b := file(2); file c = file(3); add(b.id); func main() { add(b.id); }", "2 2 | 3 2 1 ");
    expect_end("ref file b; b := make(1); b := file(2); add(b.id);", "2 | 2 1 ");
    expect_end("struct viewer { const ref file f; destructor() { add(f.id + 10); } } viewer a = { f := file(1) }; owned ref viewer b := new { f := file(2) }; ref file[2] c = { file(3), file(4) };", "| 4 3 12 2 11 1 ");
    expect_end("const ref i32 a := make(1).id; const ref i32 b := create(2).id; func list() -> owned file[] { return { file(3), file(4) }; } const ref i32 c := list()[0].id; func main() { add(a + b + c); }", "6 | 4 3 2 1 ");

    for (const bool condition : {true, false}) {
        SCOPED_TRACE(condition);
        const std::string start = std::format("bool c = {}; ", condition);
        expect_end(start + "ref file a := c ? file(1) : make(2); add(a.id);", condition ? "1 | 1 " : "2 | 2 ");
        expect_end(start + "struct viewer { ref file f; } func see(viewer v) -> bool { return look(v.f); } bool d = c && see({ f := file(1) }); add(0);", condition ? "0 | 1 " : "0 | ");
        expect_end(start + "const ref i32 a := c ? create(1).id : create(2).id; add(a);", condition ? "1 | 1 " : "2 | 2 ");
    }
}

TEST(module_lifetime_programs, destructor_reads_a_new_value_without_a_release) {
    //the stack of the start function no longer exists then
    expect_end("struct point { i32 x; i32 y; } ref point a := { x = 1, y = 2 }; const ref i32 b := 3; const i32[] c := trio(); struct s { destructor() { fill(5); add(a.x + a.y); add(b); add(c[2]); } } s d; func trio() -> i32[3] { return { 7, 8, 9 }; } func fill(i32 n) -> i32 { i32[20] x; for (i32 i = 0; i < 20; ++i) { x[i] = n + i; } return n == 0 ? x[3] : fill(n - 1); }", "| 3 3 9 ");
}

TEST(module_lifetime_programs, temporary_values) {
    expect_end("look(file(1)); look(new file(2)); i32 x = make(3).id; if (look(file(4))) { add(0); }", "1 2 3 4 0 | ");
}

TEST(module_lifetime_programs, destructor_uses_another_variable) {
    //the first one still exists, and the last one is already released
    expect_end("struct s { i32 id; destructor() { add(id); if (a !== null) { add(a.id); } if (b :== null) { add(0); } } } owned ref file a := new file(1); s x = { id = 7 }; owned ref file b := new file(2);", "| 2 7 1 0 1 ");
    expect_end("struct s { destructor() { a := null; b := null; add(0); } } owned ref file a := new file(1); s x; owned ref file b := new file(2);", "| 2 1 0 ");
    expect_end("struct s { destructor() {\nadd(b.id); } } s x; owned ref file b := new file(2);", "| 2 main.shade:3: A value that is null is used. ");
}

TEST(module_lifetime_programs, destructor_creates_objects) {
    expect_end("struct s { destructor() { owned ref file f := new file(1); file g = file(2); add(0); } } s a; owned ref s b := new s();", "| 0 2 1 0 2 1 ");
    //the variable that it changes still exists
    expect_end("owned ref file a := new file(1); struct s { destructor() { a := new file(2); } } s b;", "| 1 2 ");
}

TEST(module_lifetime_programs, runtime_error_or_exit_at_the_end) {
    //the other variables are not released
    expect_end("i32 zero; file a = file(1); struct s { destructor() {\nzero = 1 / zero; } } s b; file c = file(3);", "| 3 main.shade:3: An integer is divided by zero. ");
    expect_end("file a = file(1); struct s { destructor() { exit 5; } } s b; file c = file(3);", "| 3 exit 5 ");
}

TEST(module_lifetime_programs, objects_that_own_each_other) {
    constexpr std::string_view source = "owned ref node a := new { id = 1, next := null };\na.next := new { id = 2, next := null };\nref node last := a.next; last.next <- a; file b = file(3);";
    const auto complete_source = std::string(common) + std::string(source);

    EXPECT_EQ(describe_end(compile_source(complete_source, true), true), "| 3 1 left from line 2 1 left from line 3 ");
    EXPECT_EQ(describe_end(compile_source(complete_source, false), false), "| 3 ");
}

TEST(module_lifetime_programs, long_chain) {
    expect_run("struct node { owned ref node next; } owned ref node a; for (i32 i = 0; i < 1000000; ++i) { owned ref node b := new { next <- a }; a <- b; }", "exit code 0");
}

TEST(module_lifetime_programs, blocks_that_are_left_are_noticed) {
    constexpr std::string_view source = "struct node { owned ref node next; } owned ref node a := new node(); a.next := new node(); ref node last := a.next; last.next <- a;";

    EXPECT_EQ(describe_run(source, true), "exit code 0, and 2 blocks are left");
}

TEST(module_lifetime_programs, no_memory_left) {
    expect_run("struct part { i64 x; } struct whole { i64[4] x; owned ref part p; destructor() { } } owned ref part a := new part(); owned ref whole b := new { x = { 1, 2, 3, 4 }, p := new part() }; if (b !== null) { exit 1; }", "exit code 0", {.memory_limit = 70});
}

TEST(module_lifetime_programs, released_owner_is_null) {
    constexpr std::string_view see = "struct s { destructor() { add(a :== null ? 7 : 8); add(b :== null ? 7 : 8); a := null; b := null; add(0); } } s first; ";

    expect_end(std::string(see) + "owned ref file a := new file(1); owned file[] b := { file(2) };", "| 2 1 7 7 0 ");
}

TEST(module_lifetime_programs, released_struct_has_its_zero_value) {
    constexpr std::string_view types = "struct part { i32 x = 5; owned ref file f; i32 y; } struct whole { part p; i32 z = 6; owned file[] list; } ";
    constexpr std::string_view see = "struct s { destructor() { see(); } } s first; ";

    expect_end(std::string(types) + "func see() { add(a.p.x); add(a.p.y); add(a.z); add(a.p.f :== null ? 7 : 8); add(a.list :== null ? 7 : 8); } " + std::string(see) + "whole a = { p = { x = 1, f := new file(2), y = 3 }, z = 4, list := { file(3), file(4) } }; see();", "1 3 4 8 8 | 4 3 2 5 0 6 7 7 ");
    expect_end(std::string(types) + "func see() { foreach (ref part p in a) { add(p.x); add(p.f :== null ? 7 : 8); } } " + std::string(see) + "part[2] a = { { x = 1, f := new file(2), y = 3 }, { x = 4, f := new file(3), y = 3 } };", "| 3 2 5 7 5 7 ");
    //the object of a default value is not made again, because nothing would release it
    expect_end("struct item { owned i32[] n := { 1, 2 }; i32 x = 5; } func see() { add(a.x); add(a.n :== null ? 7 : 8); } " + std::string(see) + "item a = { x = 6 }; see();", "6 8 | 5 7 ");
}

TEST(module_lifetime_programs, released_struct_with_a_destructor_has_no_value) {
    constexpr std::string_view error = "main.shade:3: A module variable is used before it has a value. ";
    constexpr std::string_view see = "struct s { destructor() { see(); } } s first; ";

    expect_end(std::string(see) + "file a = file(1); func see() {\nadd(a.id); }", std::format("| 1 {}", error));
    expect_end(std::string(see) + "file a = file(1); func see() {\na = file(2); }", std::format("| 1 {}", error));
    expect_end(std::string(see) + "file[2] a = { file(1), file(2) }; func see() {\nadd(a[0].id); }", std::format("| 2 1 {}", error));
    expect_end("struct outer { i32 x; file f; } " + std::string(see) + "outer a = { x = 1, f = file(2) }; func see() {\nadd(a.x); }", std::format("| 2 {}", error));
    //a variable that still exists can be used
    expect_end("file a = file(1); func see() { add(a.id); a = file(2); } struct s { destructor() { see(); } } s last;", "| 1 1 2 ");
    //the destructor can use its own value through `this`
    expect_end("struct own { i32 x; destructor() { add(this.x); add(x); } } own a = { x = 3 }; func see() { add(a.x); } see();", "3 | 3 3 ");
}

TEST(module_lifetime_programs, released_struct_that_needs_a_constructor) {
    //its constructor does not run again, because nothing would release what it makes
    constexpr std::string_view type = "struct list { owned i32[] items; constructor() { items := i32[4]; } } ";

    expect_end(std::string(type) + "list a; func see() { add(i32(lengthof(a.items))); } see();", "4 | ");
    expect_end(std::string(type) + "struct s { destructor() { see(); } } s first; list a; func see() {\nadd(i32(lengthof(a.items))); }", "| main.shade:3: A module variable is used before it has a value. ");
}

TEST(module_lifetime_programs, destructor_at_the_end_changes_the_variable_that_is_released) {
    constexpr std::string_view part = "struct part { i32 id; destructor() { add(id); change(id); } } struct holder { owned ref part p; } ";

    //each object is released exactly once
    expect_end(std::string(part) + "holder a = { p := new { id = 1 } }; func change(i32 id) { a.p := null; }", "| 1 ");
    expect_end(std::string(part) + "holder a = { p := new { id = 1 } }; ref holder r := a; func change(i32 id) { r.p := null; }", "| 1 ");
    expect_end(std::string(part) + "holder[3] a = { { p := new { id = 1 } }, { p := new { id = 2 } }, { p := new { id = 3 } } }; func change(i32 id) { if (id == 3) { a[0].p := null; a[2].p := null; } }", "| 3 1 2 ");
    expect_end(std::string(part) + "owned ref part a := new { id = 1 }; func change(i32 id) { a := null; }", "| 1 ");
    expect_end(std::string(part) + "owned part[] a := { { id = 1 }, { id = 2 } }; func change(i32 id) { a := null; }", "| 2 1 ");
}

TEST(module_lifetime_programs, destructor_at_the_end_changes_a_struct_with_a_destructor) {
    //such a struct is released in steps, and only `this` or a reference can still reach its fields
    constexpr std::string_view types = "struct part { i32 id; destructor() { add(id); if (place !== null) { place.p := null; place.list := null; } } } struct holder { owned ref part p; owned part[] list; destructor() { add(0); } } ref holder place; ";

    expect_end(std::string(types) + "holder a = { p := new { id = 1 }, list := null }; place := a;", "| 0 1 ");
    expect_end(std::string(types) + "holder a = { p := new { id = 1 }, list := { { id = 2 }, { id = 3 } } }; place := a;", "| 0 3 1 2 ");
    expect_end(std::string(types) + "holder[2] a = { { p := new { id = 1 }, list := null }, { p := new { id = 2 }, list := null } }; place := a[0];", "| 0 2 1 0 ");
    expect_end(std::string(types) + "owned ref holder a := new { p := new { id = 1 }, list := null }; place := a;", "| 0 1 ");
}

TEST(module_lifetime_programs, object_that_is_stored_after_the_release_is_left_over) {
    constexpr std::string_view source = "struct part { i32 id; destructor() { add(id); if (id == 1) {\na.p := new { id = 2 }; } } } struct holder { owned ref part p; }\nholder a = { p := new { id = 1 } };";
    const auto complete_source = std::string(common) + std::string(source);

    EXPECT_EQ(describe_end(compile_source(complete_source, true), true), "| 1 1 left from line 3 ");
    EXPECT_EQ(describe_end(compile_source(complete_source, false), false), "| 1 ");
}

namespace {
    /// Its constructor and destructor can store another object in the variable, field or element with this name. The numbers below 10 do not.
    std::string create_storing_part(const std::string_view owner, const std::string_view type, const std::string_view first, const std::string_view second) {
        return std::format("struct part {{ i32 id; constructor(i32 n) {{ id = n; if (n == 20) {{ {0} := {2}; }} }} destructor() {{ add(id); if (id == 10) {{ {0} := {3}; }} }} }} {1} ", owner, type, first, second);
    }
}

TEST(module_lifetime_programs, other_code_stores_an_object_while_a_variable_is_replaced) {
    const auto source = create_storing_part("a", "", "new part(1)", "new part(2)");

    //the destructor of 10 stores 2, and the constructor of 20 replaces it by 1
    expect_end(source + "owned ref part a := new part(10); a := new part(20); add(0); add(a.id);", "10 2 1 0 20 | 20 ");
    expect_end(source + "owned ref part a := new part(10); a := new part(3); add(0);", "10 2 0 | 3 ");
    expect_end(source + "owned ref part a := new part(4); a := new part(20); add(0);", "4 1 0 | 20 ");
    expect_end(source + "func give() -> owned ref part { return new part(3); } owned ref part a := new part(10); a <- give(); add(0);", "10 2 0 | 3 ");
    expect_end(source + "bool c = true; owned ref part a := new part(10); a := c ? new part(3) : null; add(0);", "10 2 0 | 3 ");
    expect_end(source + "owned ref part a := new part(10); func main() { a := new part(20); add(0); }", "10 2 1 0 | 20 ");
}

TEST(module_lifetime_programs, other_code_stores_an_object_while_a_field_or_element_is_replaced) {
    const auto with_field = create_storing_part("a.p", "struct holder { owned ref part p; }", "new part(1)", "new part(2)");
    const auto with_element = create_storing_part("a[1]", "", "new part(1)", "new part(2)");

    expect_end(with_field + "holder a = { p := new part(10) }; a.p := new part(20); add(0);", "10 2 1 0 | 20 ");
    expect_end(with_field + "owned ref holder a := new { p := new part(10) }; a.p := new part(20); add(0);", "10 2 1 0 | 20 ");
    expect_end(with_field + "holder a = { p := new part(10) }; func change(ref holder h) { h.p := new part(20); } change(a); add(0);", "10 2 1 0 | 20 ");
    expect_end(with_element + "owned ref part[2] a = { null, new part(10) }; a[1] := new part(20); add(0);", "10 2 1 0 | 20 ");
    expect_end(with_element + "owned ref part[] a := { null, new part(10) }; a[1] := new part(20); add(0);", "10 2 1 0 | 20 ");
}

TEST(module_lifetime_programs, other_code_stores_an_array_while_a_variable_is_replaced) {
    const auto source = create_storing_part("a", "", "{ part(1), part(3) }", "{ part(2) }");

    expect_end(source + "owned part[] a := { part(10) }; a := { part(4), part(5) }; add(0);", "10 2 0 | 5 4 ");
    expect_end(source + "func give() -> owned part[] { return { part(4) }; } owned part[] a := { part(10) }; a <- give(); add(0);", "10 2 0 | 4 ");
    expect_end("bool c; struct item { i32 id; constructor() { id = 5; if (c) { c = false; a := i32[3]; } } } struct holder { owned i32[] b; } owned i32[] a := i32[2]; owned item[] d; c = true; d := item[2]; add(i32(lengthof(a)));", "3 | ");
    //the constructor for the elements stores another array in the same variable
    expect_end("struct item { i32 id; constructor() { id = 5; if (c) { c = false; a := { }; } } destructor() { add(id); } } bool c = true; owned item[] a; func main() { a := item[2]; add(0); }", "0 | 5 5 ");
}

TEST(module_lifetime_programs, other_code_stores_an_object_while_a_declaration_runs) {
    const auto source = create_storing_part("a", "", "new part(1)", "new part(2)") + "bool c = true; func set() { if (c) { a := new part(10); } } set(); add(0); ";

    expect_end(source + "owned ref part a := new part(20); add(0);", "0 10 2 1 0 | 20 ");
    expect_end(source + "owned ref part a := new part(3); add(0);", "0 10 2 0 | 3 ");
    //the new object of the destructor stays in a variable without another value
    expect_end(source + "owned ref part a; add(0);", "0 10 0 | 2 ");
}

TEST(module_lifetime_programs, other_code_changes_a_struct_while_its_declaration_runs) {
    const auto source = create_storing_part("a.p", "struct holder { owned ref part p; }", "new part(1)", "new part(2)") + "bool c = true; func set() { if (c) { a.p := new part(10); } } set(); add(0); ";

    //the old value has already been replaced by the new one
    expect_end(source + "holder a = { p := new part(3) }; add(0);", "0 10 3 0 | 2 ");
    expect_end(source + "holder a; add(0);", "0 10 0 | 2 ");
}

TEST(module_lifetime_programs, default_value_that_refers_to_a_constant) {
    //a constant is stored for the whole program, so it is not a new value
    expect_end("const i32 five = 5; struct number { const ref i32 n := five; destructor() { add(n); } } struct outer { number n; } func make() -> outer { outer o; return o; } outer a = make(); number[2] b; add(a.n.n);", "5 | 5 5 5 ");
}

TEST(module_lifetime_programs, default_value_of_a_parameter_in_the_update_of_a_for) {
    //the update is released after each pass
    expect_end("struct part { i32 id; destructor() { add(id); } } func see(const ref part p := { id = 3 }) { add(p.id + 1); } func main() { for (i32 i = 0; i < 2; see()) { ++i; } for (i32 i = 0; i < 2; look(file(i))) { ++i; } }", "4 3 4 3 1 2 | ");
}

TEST(module_lifetime_programs, exit_at_the_end_is_the_exit_code) {
    expect_run("struct s { destructor() { exit 5; } } s a;", "exit code 5");
    expect_run("struct s { destructor() { exit; } } s a;", "exit code 0");
    expect_run("struct s { destructor() { exit 5; } } s a; exit 3;", "exit code 3");
}

TEST(module_lifetime_programs, large_variable_that_no_function_uses) {
    expect_large_end("box[N] a; add(a[0].f :== null && a[N - 1].f :== null ? 1 : 0); a[0].f := new file(5); a[N - 1].f := new file(6); add(9);", "1 9 | 6 5 ");
    expect_large_end("i32[N] a; add(a[0] + a[N - 1]); a[N - 1] = 7; add(a[N - 1]);", "0 7 | ");
    expect_large_end("struct item { i32 id = 3; owned ref file f; } item[N] a; add(a[0].id + a[N - 1].id); a[N - 1].f := new file(6);", "6 | 6 ");
    expect_large_end("struct whole { i32 id = 3; box[N] list; owned ref file f; } whole a; add(a.id); a.list[N - 1].f := new file(5); a.f := new file(6);", "3 | 6 5 ");
    expect_large_end("box[1000][1234] a; a[0][0].f := new file(1); a[999][1233].f := new file(2); add(9);", "9 | 2 1 ");
}

TEST(module_lifetime_programs, large_variable_that_a_function_uses) {
    constexpr std::string_view source = "bool c = true; func set(i32 i, i32 n) { if (c) { a[i].f := new file(n); } } func is_empty(i32 i) -> bool { return a[i].f :== null; } ";

    expect_large_end(std::string(source) + "box[N] a; add(is_empty(0) && is_empty(N - 1) ? 1 : 0); set(0, 5); set(N - 1, 6); add(9);", "1 9 | 6 5 ");
    //an object that is stored before the declaration is released once
    expect_large_end(std::string(source) + "set(0, 1); set(N - 1, 2); set(77, 3); add(0); box[N] a; add(is_empty(0) && is_empty(N - 1) ? 9 : 8); set(5, 4);", "0 2 3 1 9 | 4 ");
    expect_large_end("struct item { i32 id = 3; owned ref file f; } bool c = true; func set(i32 i, i32 n) { if (c) { a[i].f := new file(n); a[i].id = n; } } func get(i32 i) -> i32 { return c ? a[i].id : 0; } add(get(N - 1)); set(0, 1); set(N - 1, 2); add(get(0)); item[N] a; add(get(0) + get(N - 1)); set(5, 4);", "3 1 2 1 6 | 4 ");
    //without a destructor
    expect_large_end("struct point { i32 x; } struct item { owned ref point p; owned i32[] list; i32 id; } bool c = true; func set(i32 i) { if (c) { a[i].p := new { x = 5 }; a[i].list := { 1, 2 }; a[i].id = 7; } } func get(i32 i) -> i32 { return !c ? 0 : a[i].id + (a[i].p :== null ? 0 : a[i].p.x) + (a[i].list :== null ? 0 : a[i].list[1]); } set(0); set(N - 1); add(get(0) + get(N - 1)); item[N] a; add(get(0) + get(N - 1)); set(3); add(get(3));", "28 0 14 | ");
    expect_large_end("bool c = true; func set(i32 i, i32 n) { if (c) { a[i] := new file(n); } } set(0, 1); set(N - 1, 2); add(0); owned ref file[N] a; add(9); set(4, 4);", "0 2 1 9 | 4 ");
}

TEST(module_lifetime_programs, large_variable_with_plain_values) {
    expect_large_end("bool c = true; func set(i32 i, i32 n) { if (c) { a[i] = n; } } func get(i32 i) -> i32 { return c ? a[i] : 0; } set(N - 1, 5); add(get(N - 1)); i32[N] a; add(get(N - 1) + get(0)); set(N - 1, 6); add(get(N - 1));", "5 0 6 | ");
    expect_large_end("struct item { i32 id = 3; f64 x; } bool c = true; func set(i32 i, i32 n) { if (c) { a[i].id = n; } } func get(i32 i) -> i32 { return c ? a[i].id : 0; } set(N - 1, 5); add(get(N - 1)); item[N] a; add(get(N - 1) + get(0));", "5 6 | ");
    //the value of another variable is copied without a place on the stack
    expect_large_end("func get(i32 i) -> i32 { return b[i]; } i32[N] a; a[N - 1] = 5; i32[N] b = a; add(get(N - 1)); a = b; add(a[N - 1]);", "5 5 | ");
}

TEST(module_lifetime_programs, large_variable_that_only_the_module_uses_gets_the_result_of_a_call) {
    //no function uses the variable, so the result is written to the variable itself
    expect_end("struct plain { i32[1000] list; } func get() -> plain { plain p; p.list[999] = 5; return p; } plain a = get(); add(a.list[999]);", "5 | ");
}

TEST(module_lifetime_programs, large_array_in_a_struct_or_array) {
    constexpr std::string_view source = "struct whole { i32 id = 3; owned ref file first; box[N] list; owned ref file last; } bool c = true; func set(i32 n) { if (c) { a.first := new file(n); a.list[0].f := new file(n + 1); a.list[N - 1].f := new file(n + 2); a.last := new file(n + 3); a.id = n; } } func get() -> i32 { return c ? a.id : 0; } ";

    expect_large_end(std::string(source) + "whole a; add(get()); set(1);", "3 | 4 3 2 1 ");
    expect_large_end(std::string(source) + "set(1); add(get()); whole a; add(get()); set(5);", "1 4 3 2 1 3 | 8 7 6 5 ");
    expect_large_end("bool c = true; func set(i32 i, i32 j, i32 n) { if (c) { a[i][j].f := new file(n); } } set(0, 0, 1); set(999, 1233, 2); set(999, 0, 3); set(0, 1233, 4); add(0); box[1000][1234] a; add(9); set(5, 5, 5);", "0 2 3 4 1 9 | 5 ");
    expect_large_end("struct row { i32 id = 3; box[1234] list; } bool c = true; func set(i32 i, i32 j, i32 n) { if (c) { a[i].list[j].f := new file(n); } } func get(i32 i) -> i32 { return c ? a[i].id : 0; } set(0, 0, 1); set(999, 1233, 2); add(0); row[1000] a; add(get(0) + get(999)); set(5, 5, 5);", "0 2 1 6 | 5 ");
}

TEST(module_lifetime_programs, large_variable_with_a_constructor_or_destructor) {
    constexpr std::string_view constructed = "i32 count = 0; struct made { i32 id; owned ref file f; constructor() { ++count; id = count; } } bool c = true; ";

    expect_large_end(std::string(constructed) + "made[N] a; add(count); add(a[0].id); add(a[N - 1].id); a[N - 1].f := new file(5);", "1234567 1 1234567 | 5 ");
    expect_large_end(std::string(constructed) + "func set(i32 i, i32 n) { a[i].f := new file(n); } func get(i32 i) -> i32 { return c ? a[i].id : 0; } made[N] a; add(count); add(get(0)); add(get(N - 1)); set(0, 5); set(N - 1, 6);", "1234567 1 1234567 | 6 5 ");
    expect_large_end(std::string(constructed) + "func set(i32 i, i32 n) { if (c) {\na[i].f := new file(n); } } set(0, 1); made[N] a;", "main.shade:3: A module variable is used before it has a value. | ");

    //the first variable is released last, and then tells how many destructors ran
    constexpr std::string_view destroyed = "i32 count = 0; i32 last = 0; struct report { destructor() { add(count); add(last); } } report r; struct counted { i32 id; destructor() { ++count; last = id; } } ";

    expect_large_end(std::string(destroyed) + "counted[N] a; a[0].id = 5; add(9);", "9 | 1234567 5 ");
    expect_large_end(std::string(destroyed) + "func set(i32 i, i32 n) { a[i].id = n; } counted[N] a; set(0, 6); add(9);", "9 | 1234567 6 ");
}

TEST(module_lifetime_programs, destructor_stores_an_object_in_another_element_while_a_large_declaration_runs) {
    //the elements are handled from the last one to the first one, so one before the current element is still released by the declaration
    const auto get_source = [](const std::string_view index) {
        return "bool c = true; struct saver { i32 id; destructor() { add(id); if (id == 1) { a[" + std::string(index) + "].s := new { id = 2 }; } } } struct item { owned ref saver s; i32 id = 3; } func set() { if (c) { a[10].s := new { id = 1 }; } } set(); add(0); item[N] a; add(9); set(); a[10].s.id = 5;";
    };

    expect_large_end(get_source("9"), "0 1 2 9 | 5 ");
    expect_large_end(get_source("0"), "0 1 2 9 | 5 ");
    expect_large_end(get_source("11"), "0 1 9 | 2 5 ");
    expect_large_end(get_source("N - 1"), "0 1 9 | 2 5 ");
    //the element has its new value already, so it keeps the object, which `set` then replaces
    expect_large_end(get_source("10"), "0 1 9 2 | 5 ");
}

TEST(module_lifetime_programs, default_value_with_an_object_in_a_large_variable) {
    expect_large_end("i32 count = 0; struct report { destructor() { add(count); } } report r; struct part { i32 id; destructor() { ++count; } } struct item { owned part[] p := { { id = 4 } }; } bool c = true; func get(i32 i) -> i32 { return c ? a[i].p[0].id : 0; } add(get(0) + get(N - 1)); item[N] a; add(count); add(get(0) + get(N - 1));", "8 1234567 8 | 2469134 ");
}

TEST(module_lifetime_programs, use_of_a_large_variable_makes_no_copy) {
    //moved to a variable that no function uses, and the zero value is left behind
    expect_large_end("box[N] a; a[N - 1].f := new file(1); box[N] b <- a; add(b[N - 1].f.id); func is_empty() -> bool { return a[N - 1].f :== null; } add(is_empty() ? 7 : 8); func set() { a[0].f := new file(2); } set();", "1 7 | 1 2 ");
    expect_large_end("struct made { owned ref file f; i32 id; constructor() { id = 5; } } made[N] a; a[N - 1].f := new file(1); a[N - 1].id = 6; made[N] b <- a; add(b[N - 1].id); func get() -> i32 { return a[N - 1].id; } func is_empty() -> bool { return a[N - 1].f :== null; } add(get()); add(is_empty() ? 1 : 0);", "6 5 1 | 1 ");
    expect_large_end("struct whole { i32 id = 3; box[N] list; } whole a; a.id = 4; a.list[N - 1].f := new file(1); whole b <- a; func get() -> i32 { return a.id; } add(get()); add(b.id);", "3 4 | 1 ");
    expect_large_end("box[N] a; i32 count = 0; foreach (ref box b in a) { ++count; } add(count);", "1234567 | ");
    expect_large_end("func fill(i32[] list) { list[N - 1] = 5; } func sum(i32[] list) -> i32 { return i32(lengthof(list)) + list[N - 1]; } i32[N] a; fill(a); add(sum(a));", "1234572 | ");
    expect_large_end("i32[N] a; i32[N] b; a[N - 1] = 5; b[N - 1] = 6; bool c = true; a = c ? b : a; add(a[N - 1]);", "6 | ");
    expect_large_end("struct whole { i32[N] list; i32 id; } whole a; a.list[N - 1] = 5; whole b = a; func get() -> i32 { return b.list[N - 1]; } add(get()); a.id = 7; b = a; add(b.id);", "5 7 | ");
}

TEST(module_lifetime_programs, declaration_handles_the_fields_in_the_reverse_order_of_their_declaration) {
    //the destructor of an old value shows which of the other fields already have their new value
    constexpr std::string_view source = "bool c = true; struct viewer { i32 id; destructor() { add(id); add(a.first * 10 + a.last); } } struct whole { i32 first = 3; owned ref viewer v; owned ref file[2] list; owned ref viewer w; i32 last = 4; } func set() { if (c) { a.first = 5; a.last = 6; a.v := new { id = 1 }; a.w := new { id = 2 }; a.list[0] := new file(7); a.list[1] := new file(8); } } ";

    expect_end(std::string(source) + "set(); add(0); whole a; add(9);", "0 2 54 8 7 1 54 9 | ");
    //the old values of several fixed arrays
    expect_end("bool c = true; struct pair { box[2] x; box[2] y; } func set(i32 i, i32 n) { if (c) { a[i].x[0].f := new file(n); a[i].x[1].f := new file(n + 1); a[i].y[0].f := new file(n + 2); a[i].y[1].f := new file(n + 3); } } set(0, 1); set(1, 5); add(0); pair[2] a; add(9);", "0 8 7 6 5 4 3 2 1 9 | ");
}

TEST(module_lifetime_programs, constructors_run_from_the_first_element_to_the_last) {
    constexpr std::string_view source = "i32 count = 0; struct made { i32 id; constructor() { ++count; id = count; add(id); } } struct row { made first; made[2] list; made last; owned ref file f; } func get() -> i32 { return a[1].list[1].id; } ";

    expect_end(std::string(source) + "row[2] a; add(9);", "1 2 3 4 5 6 7 8 9 | ");
    expect_end(std::string(source) + "row[2] a; add(9); add(get());", "1 2 3 4 5 6 7 8 9 7 | ");
    expect_end("i32 count = 0; struct made { i32 id; constructor() { ++count; id = count; add(id); } } struct row { made first; made[2] list; made last; owned ref file f; } row[2] a; add(a[1].list[1].id);", "1 2 3 4 5 6 7 8 7 | ");
}

TEST(module_lifetime_programs, large_array_is_moved_to_another_variable) {
    constexpr std::string_view check = "func is_empty(i32 i) -> bool { return a[i].f :== null; } ";

    //the old elements are released from the last one to the first one
    expect_large_end(std::string(check) + "box[N] a; box[N] b; a[0].f := new file(1); a[N - 1].f := new file(2); b[0].f := new file(3); b[N - 1].f := new file(4); b[5].f := new file(5); b <- a; add(9); add(b[0].f.id); add(is_empty(0) && is_empty(N - 1) ? 7 : 8);", "4 5 3 9 1 7 | 2 1 ");
    //in a function
    expect_large_end(std::string(check) + "box[N] a; box[N] b; a[0].f := new file(1); b[N - 1].f := new file(4); func move() { b <- a; } move(); add(is_empty(0) ? 7 : 8); move(); add(9);", "4 7 1 9 | ");
    //owned objects without a struct around them
    expect_large_end("owned ref file[N] a; owned ref file[N] b; a[0] := new file(1); a[N - 1] := new file(2); b[0] := new file(3); b[N - 1] := new file(4); b <- a; add(9);", "4 3 9 | 2 1 ");
    //structs with a destructor: the zero values that are left behind are values too
    expect_large_end("i32 count = 0; i32 sum = 0; struct report { destructor() { add(count); add(sum); } } report r; struct part { i32 id; destructor() { ++count; sum += id; } } func move() { b <- a; } part[N] a; part[N] b; a[0].id = 5; a[N - 1].id = 6; b[3].id = 7; move(); add(count); add(sum); add(b[0].id + b[N - 1].id);", "1234567 7 11 | 3703701 18 ");
}

TEST(module_lifetime_programs, large_array_is_moved_to_a_new_variable) {
    constexpr std::string_view source = "bool c = true; func set(i32 i, i32 n) { if (c) { a[i].f := new file(n); } } func get(i32 i) -> i32 { return a[i].f :== null ? 0 : a[i].f.id; } ";

    expect_large_end(std::string(source) + "box[N] b; b[0].f := new file(3); b[7].f := new file(4); set(0, 1); set(N - 1, 2); add(0); box[N] a <- b; add(9); add(get(0) * 10 + get(7)); set(0, 5);", "0 2 1 9 34 3 | 4 5 ");
    expect_large_end("func get(i32 i) -> i32 { return a[i]; } i32[N] b; b[N - 1] = 5; i32[N] a <- b; func left() -> i32 { return b[N - 1]; } add(get(N - 1)); add(left());", "5 0 | ");
}

TEST(module_lifetime_programs, large_array_without_a_destructor_is_moved) {
    constexpr std::string_view source = "struct point { i32 x; } struct item { owned ref point p; owned i32[] list; } func fill(item[] a, i32 n) { a[N - 1].p := new { x = n }; a[0].list := { n, n + 1 }; } func get(item[] a) -> i32 { return (a[N - 1].p :== null ? 0 : a[N - 1].p.x) * 10 + (a[0].list :== null ? 0 : a[0].list[1]); } item[N] a; item[N] b; ";

    expect_large_end(std::string(source) + "func move() { b <- a; } fill(a, 1); fill(b, 5); move(); add(get(a)); add(get(b));", "0 12 | ");
    expect_large_end(std::string(source) + "func move() { b <- b; } fill(b, 5); move(); b <- b; add(get(b));", "56 | ");
}

TEST(module_lifetime_programs, large_array_with_plain_values_is_moved) {
    expect_large_end("i32[N] a; i32[N] b; func move() { b <- a; } func same() { b <- b; } func left() -> i32 { return a[N - 1]; } a[N - 1] = 5; b[0] = 6; move(); same(); b <- b; add(b[N - 1]); add(b[0]); add(left());", "5 0 0 | ");
    expect_large_end("struct item { i32 id = 3; } item[N] a; item[N] b; func move() { b <- a; } func same() { b <- b; } func left() -> i32 { return a[N - 1].id; } a[N - 1].id = 5; move(); same(); add(b[N - 1].id); add(b[0].id); add(left());", "5 3 3 | ");
    expect_large_end("bool c = false; i32[N] a; i32[N] b; i32[N] d; d[N - 1] = 7; b <- c ? a : d; add(b[N - 1]);", "7 | ");
    //the constructor runs for each element that is left behind, the last one first
    expect_large_end("i32 count = 0; struct made { i32 id; constructor() { ++count; id = count; } } made[N] a; made[N] b; func move() { b <- a; } func same() { b <- b; } func left(i32 i) -> i32 { return a[i].id; } count = 0; move(); add(count); add(b[0].id); add(left(N - 1)); add(left(0)); same(); add(b[0].id); add(count);", "1234567 1 1 1234567 1 2469134 | ");
}

TEST(module_lifetime_programs, large_array_in_a_struct_or_array_is_moved) {
    constexpr std::string_view source = "struct whole { i32 id = 3; owned ref file first; box[N] list; owned ref file last; } func fill(ref whole a, i32 n) { a.id = n; a.first := new file(n); a.list[0].f := new file(n + 1); a.list[N - 1].f := new file(n + 2); a.last := new file(n + 3); } func is_empty(ref whole a) -> bool { return a.first :== null && a.list[0].f :== null && a.list[N - 1].f :== null && a.last :== null; } whole a; whole b; func move() { b <- a; } fill(a, 11); fill(b, 21); ";

    expect_large_end(std::string(source) + "move(); add(b.id); add(a.id); add(is_empty(a) ? 7 : 8);", "24 23 22 21 11 3 7 | 14 13 12 11 ");
    expect_large_end(std::string(source) + "b.list <- a.list; add(b.id); add(a.id);", "23 22 21 11 | 24 13 12 21 14 11 ");
    expect_large_end("box[1000][1234] a; box[1000][1234] b; a[0][0].f := new file(1); a[999][1233].f := new file(2); b[0][0].f := new file(3); b[0][1].f := new file(4); b[999][0].f := new file(5); b <- a; add(9);", "5 4 3 9 | 2 1 ");
    //one row
    expect_large_end("box[2][N] a; a[0][0].f := new file(1); a[1][N - 1].f := new file(2); func move(i32 i, i32 j) { a[i] <- a[j]; } move(1, 1); move(0, 0); add(a[0][0].f.id + a[1][N - 1].f.id); move(0, 1); add(9);", "3 1 9 | 2 ");
}

TEST(module_lifetime_programs, large_array_is_moved_to_itself) {
    expect_large_end("box[N] a; a[0].f := new file(1); a[N - 1].f := new file(2); a <- a; func move() { a <- a; } move(); add(a[0].f.id * 10 + a[N - 1].f.id);", "12 | 2 1 ");
}

TEST(module_lifetime_programs, destructor_uses_the_arrays_of_a_move) {
    //the elements are handled from the last one to the first one
    const auto get_source = [](const std::string_view place) {
        return "struct saver { i32 id; destructor() { add(id); if (id == 1) { " + std::string(place) + ".s := new { id = 2 }; } } } struct item { owned ref saver s; } item[N] a; item[N] b; func get(ref item i) -> i32 { return i.s :== null ? 0 : i.s.id; } func move() { b <- a; } b[10].s := new { id = 1 }; a[10].s := new { id = 3 }; move(); add(9); add(get(a[9]) * 10 + get(b[9])); ";
    };

    //an object in the target that is still replaced
    expect_large_end(get_source("b[9]"), "1 2 9 0 | 3 ");
    //the element has its new value already
    expect_large_end(get_source("b[10]"), "1 3 9 0 | 2 ");
    expect_large_end(get_source("b[11]"), "1 9 0 | 2 3 ");
    //an object in the source that is still moved
    expect_large_end(get_source("a[9]"), "1 9 2 | 3 2 ");
    //the source has its zero value already
    expect_large_end(get_source("a[10]"), "1 9 0 | 3 2 ");
    expect_large_end(get_source("a[11]"), "1 9 0 | 3 2 ");
}

TEST(module_lifetime_programs, destructor_ends_the_program_during_a_move) {
    constexpr std::string_view source = "i32 zero = 0; struct ender { i32 id; destructor() { add(id); if (id == 1) {\n";
    constexpr std::string_view rest = " } } } struct item { owned ref ender e; } item[N] a; item[N] b; b[10].e := new { id = 1 }; b[9].e := new { id = 3 }; b[11].e := new { id = 4 }; a[10].e := new { id = 5 }; b <- a; add(9);";

    expect_large_end(std::string(source) + "id = 1 / zero;" + std::string(rest), "4 1 main.shade:3: An integer is divided by zero. | ");
    expect_large_end(std::string(source) + "exit 3;" + std::string(rest), "4 1 | ");
}

TEST(module_lifetime_programs, large_array_is_moved_from_an_object) {
    expect_large_end("i32 rows = 2; owned box[][N] h := box[rows][N]; box[N] a; h[1][0].f := new file(1); h[1][N - 1].f := new file(2); a[3].f := new file(3); a <- h[1]; add(h[1][0].f :== null ? 7 : 8); h[0] <- a; add(h[0][0].f.id); h[1] <- h[0]; h[1] <- h[1]; add(9);", "3 7 1 9 | 2 1 ");
}

TEST(module_lifetime_programs, constructor_cannot_run_in_a_default_value) {
    //so a default value never shows in which order the elements and fields are made
    expect_compile_error("i32 count = 0; struct made { constructor() { ++count; } } struct item { owned made[] m := made[1]; } item[2] a;", "The elements of this array need a constructor, so it is not a constant expression.");
    expect_compile_error("struct item { owned ref file f := new file(1); } item[2] a;", "Expected a constant expression.");
}

TEST(module_lifetime_programs, array_without_a_zero_value_is_moved) {
    //the variable gets a flag, because nothing can be left behind in it
    expect_end("file[2] a = { file(1), file(2) }; file[2] b = { file(3), file(4) }; b <- a; add(9);", "4 3 9 | 2 1 ");
    expect_end("bool c = true; file[2] a = { file(1), file(2) }; file[2] b = { file(3), file(4) }; if (c) { b <- a; } add(9);", "4 3 9 | 2 1 ");
    expect_end("bool c = true; file[2] a = { file(1), file(2) }; file[2] b = { file(3), file(4) }; if (!c) { b <- a; } add(9);", "9 | 4 3 2 1 ");
    expect_end("file[2] a = { file(1), file(2) }; file[2] b <- a; a <- b; b = { file(3), file(4) }; a <- a; add(9);", "9 | 4 3 2 1 ");
}

TEST(module_lifetime_programs, strings_that_a_destructor_uses) {
    //the variables are released before the destructor runs, which then finds their zero values. The texts are made while the program runs.
    constexpr std::string_view types = "func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } struct person { string name = \"abc\"; string city = 12; string other; string[2] list = { \"z\", null }; } struct watcher { destructor() { add(a.name == \"abc\" ? 1 : 2); add(a.city == \"12\" ? 3 : 4); add(a.other == null ? 5 : 6); add(a.list[0] == \"z\" ? 7 : 8); add(b == null ? 9 : 10); a.name = make(\"q\"); a.name = null; } } ";

    expect_end(std::string(types) + "watcher w; person a = { name = make(\"n\"), city = make(\"c\"), other = make(\"o\"), list = { make(\"l\"), make(\"m\") } }; string b = make(\"b\");", "| 1 3 5 7 9 ");
    expect_end(std::string(types) + "watcher w; person a; string b;", "| 1 3 5 7 9 ");
}

TEST(module_lifetime_programs, strings_stay_until_the_end) {
    constexpr std::string_view types = "func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } struct watcher { string text; destructor() { string other = make(\"##\"); add(text == \"w1\" ? 1 : 2); } } ";

    expect_end(std::string(types) + "watcher a = { text = make(\"w1\") }; owned ref watcher b := new watcher { text = a.text }; watcher[2] c = { { text = b.text }, { text = make(\"w1\") } }; string d = a.text;", "| 1 1 1 1 ");
}
