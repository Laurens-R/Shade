//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/limits.hpp>

#include "added_numbers.hpp"

namespace {
    /// The size of a `box[N]` and a `whole`.
    constexpr size_t large_size = large_count * 16;

    /// `get(n)` adds `n`, and gives a value with a file `n + 1` in the first element, and `n + 2` in the last one.
    constexpr std::string_view whole = "struct whole { box[N] list; } box[N] made; func get(i32 n) -> whole { add(n); made[0].f := new file(n + 1); made[N - 1].f := new file(n + 2); return { list <- made }; } "
                                       "func show(ref whole w) { add(w.list[0].f :== null ? 0 : w.list[0].f.id); add(w.list[N - 1].f :== null ? 0 : w.list[N - 1].f.id); } ";

    /// The same with elements that own something without a destructor. `n` is in the first element and `n + 1` in the last one.
    constexpr std::string_view simple = "struct point { i32 x; } struct item { owned ref point p; i64 y; } struct simple { item[N] list; } item[N] made; func get(i32 n) -> simple { add(n); made[0].p := new { x = n }; made[N - 1].p := new { x = n + 1 }; return { list <- made }; } "
                                        "func show(ref simple s) { add(s.list[0].p.x); add(s.list[N - 1].p.x); } ";

    /// The same with numbers.
    constexpr std::string_view plain = "struct plain { i64 id; i64[N] list; } i64[N] made; func get(i32 n) -> plain { add(n); made[0] = n; made[N - 1] = n + 1; return { id = n, list = made }; } func show(ref plain p) { add(i32(p.list[0])); add(i32(p.list[N - 1])); } ";

    constexpr std::string_view no_memory = "main.shade:3: There is no memory left. | ";

    std::string join(const std::string_view first, const std::string_view second) {
        return std::string(first) + std::string(second);
    }
}

TEST(large_value_programs, result_of_a_call) {
    for (const std::string_view assignment : {"=", "<-"}) {
        const std::string statement = std::format("a {} get(10);", assignment);

        //the last old element is released first
        expect_large_end(join(whole, "whole a; a = get(1); " + statement + " show(a); add(9);"), "1 10 3 2 11 12 9 | 12 11 ");
        expect_large_end(join(whole, "whole a; func set() { " + statement + " } a = get(1); set(); show(a);"), "1 10 3 2 11 12 | 12 11 ");
        expect_large_end(join(simple, "simple a; a = get(1); " + statement + " show(a);"), "1 10 10 11 | ");
        expect_large_end(join(plain, "plain a; a = get(1); " + statement + " show(a);"), "1 10 10 11 | ");
    }

    //an array itself
    expect_large_end("i64[N] made; func get(i64 n) -> i64[N] { made[N - 1] = n; return made; } i64[N] a; a = get(5); add(i32(a[N - 1])); a <- get(6); add(i32(a[N - 1]));", "5 6 | ");
}

TEST(large_value_programs, new_value_uses_the_old_one) {
    expect_large_end(join(whole, "whole a; func next() -> whole { return get(a.list[N - 1].f.id); } a = get(1); a = next(); a <- next(); show(a);"), "1 3 3 2 5 5 4 6 7 | 7 6 ");
    expect_large_end(join(plain, "plain a; func next() -> plain { return get(i32(a.list[N - 1])); } a = get(1); a = next(); a <- next(); show(a);"), "1 2 3 3 4 | ");
    //the list writes the first field before it reads it for the second one
    expect_large_end(join(plain, "plain a; a.id = 3; made[1] = 5; a = { list = made, id = a.id + a.list[1] + 1 }; add(i32(a.id)); add(i32(a.list[1]));"), "4 5 | ");
}

TEST(large_value_programs, list) {
    expect_large_end(join(whole, "whole a; a = get(1); box[N] b; b[0].f := new file(5); b[N - 1].f := new file(6); add(0); a = { list <- b }; show(a); add(9);"), "1 0 3 2 5 6 9 | 6 5 ");
    expect_large_end(join(whole, "whole a; a = get(1); func set() { made[7].f := new file(5); a <- { list <- made }; } set(); add(a.list[7].f.id); add(made[7].f :== null ? 1 : 0);"), "1 3 2 5 1 | 5 ");
    //a dynamic array of large elements
    expect_large_end(join(whole, "owned whole[] a := { get(1), get(3) }; a := { get(5) }; show(a[0]); a = { get(7) }; show(a[0]);"), "1 3 5 5 4 3 2 6 7 7 7 6 8 9 | 9 8 ");
    expect_large_end(join(plain, "owned plain[] a := { get(1), get(3) }; a = { get(5), a[0] }; show(a[0]); show(a[1]);"), "1 3 5 5 6 1 2 | ");
    //a list as an argument
    expect_large_end(join(plain, "func last(plain[] a) -> i32 { return i32(a[lengthof(a) - 1].list[N - 1]); } add(last({ get(1), get(3) }));"), "1 3 4 | ");
}

TEST(large_value_programs, new_with_a_list) {
    expect_large_end(join(whole, "owned ref whole a; func set() { a := new { list <- made }; } made[3].f := new file(4); set(); add(a.list[3].f.id); add(made[3].f :== null ? 1 : 0); a := new { list <- a.list }; add(a.list[3].f.id);"), "4 1 4 | 4 ");
    expect_large_end(join(plain, "func set() { made[1] = 5; owned ref plain a := new { id = 3, list = made }; add(i32(a.id + a.list[1])); a := new { id = 4, list = a.list }; add(i32(a.id + a.list[1])); } set();"), "8 9 | ");
    //on one of two paths
    expect_large_end(join(whole, "func set(bool c) { made[1].f := new file(5); owned ref whole a := c ? new { list <- made } : null; add(a :== null ? 0 : 1); a := c && a !== null ? null : new { list <- made }; add(a :== null ? 0 : 1); } set(true); set(false);"), "1 5 0 0 1 5 | ");
}

TEST(large_value_programs, new_with_a_list_without_memory_for_the_object) {
    //the values stay in the block until the end of the statement, and then the block is given back
    constexpr size_t for_the_values = large_size + 100;

    expect_large_end(join(whole, "owned ref whole a; func set(i32 n) { made[0].f := new file(n); made[N - 1].f := new file(n + 1); a := new { list <- made }; add(a :== null ? 7 : 8); } set(1); set(3); add(9);"), "2 1 7 4 3 7 9 | ", for_the_values);
    expect_large_end(join(plain, "func set() { owned ref plain a := new { id = 1, list = made }; add(a :== null ? 7 : 8); a := new { id = 1, list = made }; add(9); } set(); set();"), "7 9 7 9 | ", large_count * 8 + 100);
    //several owners in one block
    expect_large_end("struct pair { file x; box[N] list; owned ref file f; } box[N] made; func test(bool c, i32 n) { made[1].f := new file(n); owned ref pair p := c ? new { x = file(n + 1), f := new file(n + 2), list <- made } : null; add(p :== null ? 7 : 8); } test(true, 1); test(false, 4); test(true, 5);", "1 3 2 7 7 4 5 7 6 7 | ", for_the_values);
    //in a loop condition and an argument
    expect_large_end(join(whole, "i32 count = 0; func is_null(ref whole w) -> bool { ++count; return w :== null; } func test() { while (count < 3 && is_null(new { list <- made })) { made[1].f := new file(count); } } test();"), "1 2 | 3 ", for_the_values);
}

TEST(large_value_programs, no_memory_leaves_everything_as_it_was) {
    //one byte too little, so `get` never runs
    const auto expect_no_memory = [](const std::string_view source, const std::string_view numbers, const size_t needed_memory) {
        expect_large_end(source, std::string(numbers) + std::string(no_memory), needed_memory - 1);
    };

    //the old value has a destructor, so it needs a block too
    expect_no_memory(join(whole, "whole a; add(0);\na = get(1);"), "0 ", large_size * 2);
    expect_no_memory(join(whole, "whole a; add(0);\na <- get(1);"), "0 ", large_size * 2);
    expect_no_memory(join(whole, "whole a; func set() {\na = { list <- made }; } set();"), "", large_size * 2);
    expect_no_memory(join(simple, "simple a; add(0);\na = get(1);"), "0 ", large_size);
    expect_no_memory(join(plain, "plain a; add(0);\na = get(1);"), "0 ", large_count * 8 + 8);
    expect_no_memory(join(plain, "plain a; add(0);\na <- get(1);"), "0 ", large_count * 8 + 8);
    expect_no_memory(join(whole, "owned ref whole a; func set() {\na := new { list <- made }; } set();"), "", large_size);
    expect_no_memory(join(whole, "owned whole[] a; func set() {\na := { get(1) }; } set();"), "", large_size);
    expect_no_memory(join(plain, "plain[1] a; plain[] b := a; func set() {\nb = { get(1) }; } set();"), "", large_count * 8 + 8);
    //the declaration
    expect_no_memory(join(whole, "func use() { add(a.list[0].f.id); }\nwhole a = get(1); use();"), "", large_size * 2);
    expect_no_memory(join(plain, "func use() { add(i32(a.id)); }\nplain a = get(1); use();"), "", large_count * 8 + 8);
    //the operator is on another line than the value
    expect_no_memory(join(whole, "owned ref whole a; func set() {\na := \nnew { list <- made }; } set();"), "", large_size);
    expect_no_memory(join(whole, "owned whole[] a; func set() {\na := \n{ get(1) }; } set();"), "", large_size);
    //both branches use the same block, which is requested before the condition
    expect_no_memory(join(whole, "whole a; func is_first() -> bool { add(5); return true; } func set() {\na <- is_first() ? get(1) : get(2); } set();"), "", large_size * 2);
}

TEST(large_value_programs, exactly_enough_memory) {
    //the blocks of the first assignment have been given back before the second one
    expect_large_end(join(plain, "plain a; a = get(1); a <- get(2); a = get(3); show(a);"), "1 2 3 3 4 | ", large_count * 8 + 8);
    //four files of 4 bytes: two old ones and two new ones
    expect_large_end(join(whole, "whole a; a = get(1); a <- get(3); a = get(5); show(a);"), "1 3 3 2 5 5 4 6 7 | 7 6 ", large_size * 2 + 16);
}

TEST(large_value_programs, places_at_the_limit) {
    constexpr size_t limit = shade::limits::maximum_temporary_slot_size;
    const auto get_source = [](const std::string_view types, const size_t size, const std::string_view statement) {
        return std::format("{} func test() {{\n{} }} test(); add(9);", std::vformat(types, std::make_format_args(size)), statement);
    };

    //at the limit there is room on the stack, so no memory is needed
    constexpr std::string_view numbers = "i8[{0}] made; i8[{0}] a; func get() -> i8[{0}] {{ return made; }} bool c = true; ";
    expect_end(get_source(numbers, limit, "a = get();"), "9 | ", 0);
    expect_end(get_source(numbers, limit + 1, "a = get();"), no_memory, limit);
    expect_end(get_source(numbers, limit + 1, "a = get();"), "9 | ", limit + 1);
    expect_end(get_source(numbers, limit + 1, "a <- get();"), no_memory, limit);
    expect_end(get_source(numbers, limit + 1, "a <- get();"), "9 | ", limit + 1);
    //without a new value, no temporary place is needed
    expect_end(get_source(numbers, limit + 1, "a = made; a <- made; a = c ? a : made;"), "9 | ", 0);
    expect_end(get_source(numbers, limit + 1, "a = c ? get() : made;"), "9 | ", limit + 1);

    constexpr std::string_view list = "struct item {{ i8[{0}] list; }} i8[{0}] made; ";
    expect_end(get_source(list, limit, "owned ref item a := new { list = made }; add(a :== null ? 1 : 0);"), "1 9 | ", limit - 1);
    expect_end(get_source(list, limit + 1, "owned ref item a := new { list = made }; add(a :== null ? 1 : 0);"), no_memory, limit);
    expect_end(get_source(list, limit + 1, "owned ref item a := new { list = made }; add(a :== null ? 1 : 0);"), "1 9 | ", limit + 1);
    expect_end(get_source(list, limit + 1, "owned item[] a := { { list = made } }; add(i32(lengthof(a)));"), "1 9 | ", 2 * (limit + 1));
}

TEST(large_value_programs, struct_with_its_own_destructor) {
    constexpr std::string_view source = "struct sealed { i32 id; box[N] list; destructor() { add(id); } } sealed a; sealed b; func move() { a <- b; } ";

    //first the destructor of the old value, and then its fields
    expect_large_end(join(source, "a.id = 1; a.list[N - 1].f := new file(2); b.id = 3; b.list[0].f := new file(4); move(); add(9); add(a.id); add(a.list[0].f.id); add(b.id);"), "1 2 9 3 4 0 | 0 3 4 ");
    expect_large_end(join(source, "a.id = 1; b.id = 3; a <- b; add(9);"), "1 9 | 0 3 ");
    //without a zero value, because the constructor needs one
    expect_large_end("struct sealed { i32 id; i64[N] list; constructor(i32 n) { id = n; } destructor() { add(id); } } sealed a = sealed(1); sealed b = sealed(2); a <- b; add(9);", "1 9 | 2 ");
    expect_large_end("struct made { i32 id; box[N] list; constructor(i32 n) { id = n; } } made a = made(1); a.list[3].f := new file(1); made b = made(2); b.list[4].f := new file(2); a <- b; add(a.id); a = made(5); add(a.id);", "1 2 2 5 | ");
    //`this` of the destructor is the old value, and the variable has the new one
    expect_large_end("bool c = true; struct sealed { i32 id; box[N] list; destructor() { add(id); if (c) { add(show()); } } } func show() -> i32 { return a.id; } sealed a; sealed b; a.id = 1; b.id = 3; a <- b; c = false;", "1 3 | 0 3 ");
}

TEST(large_value_programs, large_elements_without_an_array) {
    //the element cannot be divided, so the loop uses the same two blocks each time
    constexpr std::string_view source = "struct sealed { i32 id; i64[1000] list; destructor() { if (id > 0) { add(id); } } } sealed[100] a; sealed[100] b; func move() { a <- b; } ";

    expect_end(join(source, "a[0].id = 1; a[99].id = 2; b[0].id = 3; b[99].id = 4; move(); add(9); move(); add(8);"), "2 1 9 4 3 8 | ", 2 * 8008);
    expect_end(join(source, "a[0].id = 1; add(5); func again() {\na <- b; } again();"), "5 " + std::string(no_memory), 2 * 8008 - 1);
}

TEST(large_value_programs, large_elements_of_a_dynamic_array) {
    constexpr std::string_view source = "struct sealed { i32 id; i64[1000] list; destructor() { if (id > 0) { add(id); } } } func fill(i32 n) -> owned sealed[] { add(n); owned sealed[] a := sealed[2]; a[0].id = n + 1; a[1].id = n + 2; return a; } ";

    //the elements are swapped one by one
    expect_end(join(source, "owned sealed[] a <- fill(10); a = fill(20); add(9); add(a[0].id);"), "10 20 12 11 9 21 | 22 21 ");
    expect_end(join(source, "sealed[2] a; a = fill(20); add(9); a = fill(30);"), "20 9 30 22 21 | 32 31 ");
    //the place for one element is requested before the call
    expect_end(join(source, "sealed[2] a; add(9);\na = fill(20);"), "9 " + std::string(no_memory), 8007);
}

TEST(large_value_programs, optional_parts) {
    constexpr std::string_view start = "bool yes = true; bool no = false; whole a; func size(ref whole w) -> i32 { return w.list[0].f.id; } func use(ref whole w) -> bool { return w :== null || w.list[0].f :== null || w.list[0].f.id > 0; } ";

    expect_large_end(join(whole, join(start, "a = yes ? get(1) : get(5); a <- no ? get(11) : get(15); show(a);")), "1 15 3 2 16 17 | 17 16 ");
    //a list in a part that does not always run
    expect_large_end(join(whole, join(start, "bool b = false; func test(bool c) { made[0].f := new file(3); b = c && use(new { list <- made }); add(b ? 1 : 0); b = c || use(new { list <- made }); add(b ? 1 : 0); } test(true); test(false);")), "3 1 1 0 3 1 | ");
    expect_large_end(join(whole, join(start, "func pick(bool c) -> whole { return c ? get(20) : get(30); } a = pick(yes && no || use(a)); a = pick(yes && no); show(a);")), "20 30 22 21 31 32 | 32 31 ");
}

TEST(large_value_programs, loops_and_recursion) {
    constexpr size_t limit = large_size * 3;

    //each pass gives its blocks back
    expect_large_end(join(whole, "whole a; for (i32 i = 1; i < 6; ++i) { a = get(10 * i); if (i == 2) { continue; } if (i == 4) { break; } } show(a);"), "10 20 12 11 30 22 21 40 32 31 41 42 | 42 41 ", limit);
    //a call in the value replaces a large value itself, and has blocks of its own
    expect_large_end(join(plain, "plain[3] a; func fill(i32 n) -> plain { if (n > 0) { a[n - 1] = fill(n - 1); add(i32(a[n - 1].id)); } return get(n); } plain b; b = fill(3); add(i32(b.id));"), "0 0 1 1 2 2 3 3 | ");
    expect_large_end(join(whole, "whole[2] a; func fill(i32 n) -> whole { if (n > 0) { a[n - 1] <- fill(n - 1); } return get(n * 10); } whole b; b = fill(2); b = fill(2); show(b);"), "0 10 20 0 2 1 10 12 11 20 22 21 21 22 | 22 21 12 11 2 1 ");
}

TEST(large_value_programs, declaration_of_a_variable_that_a_function_uses) {
    constexpr std::string_view set = "bool c = true; func set(i32 n) { if (c) { a.list[0].f := new file(n); a.list[N - 1].f := new file(n + 1); } } ";

    expect_large_end(join(whole, join(set, "set(6); whole a = get(1); show(a); set(20); add(9);")), "1 7 6 2 3 2 3 9 | 21 20 ");
    expect_large_end(join(whole, join(set, "set(6); whole a <- get(1); show(a);")), "1 7 6 2 3 | 3 2 ");
    expect_large_end(join(whole, join(set, "box[N] b; b[5].f := new file(4); set(6); whole a = { list <- b }; add(a.list[5].f.id);")), "7 6 4 | 4 ");
    //the initial value uses the old one
    expect_large_end(join(whole, join(set, "func next() -> whole { return get(c ? a.list[N - 1].f.id : 0); } set(6); whole a = next(); show(a);")), "7 7 6 8 9 | 9 8 ");
    expect_large_end(join(simple, "bool c = true; func set() { if (c) { a.list[3].p := new { x = 1 }; } } set(); simple a = get(4); set(); show(a);"), "4 4 5 | ");
    expect_large_end(join(plain, "bool c = true; func set() { if (c) { a.list[0] = 7; } } func next() -> plain { return get(c ? i32(a.list[0]) : 0); } set(); plain a = next(); show(a);"), "7 7 8 | ");
    expect_large_end(join(plain, "bool c = true; func set() { if (c) { a.list[0] = 7; } } func next() -> plain { return get(c ? i32(a.list[0]) : 0); } set(); plain a <- next(); show(a);"), "7 7 8 | ");
}

TEST(large_value_programs, first_value_of_a_field_in_a_constructor) {
    //the result of the call is only moved, because the field has no old value
    expect_large_end(join(whole, "struct outer { whole w; plain p; constructor() { w = get(1); p = number(5); } } struct plain { i64 id; i64[N] list; } plain numbers; func number(i32 n) -> plain { numbers.id = n; return numbers; } outer a = outer(); show(a.w); add(i32(a.p.id));"), "1 2 3 5 | 3 2 ");
    expect_large_end(join(whole, "struct outer { whole w; constructor() { w <- get(1); w <- get(3); } } outer a; show(a.w);"), "1 3 3 2 4 5 | 5 4 ");
}

TEST(large_value_programs, large_local_variables) {
    //this needs no memory, so the first value goes directly to the variable
    expect_end("struct plain { i64[20000] list; } plain made; func get() -> plain { return made; } func test() { made.list[7] = 5; plain a = get(); add(i32(a.list[7])); plain b <- get(); add(i32(b.list[7])); plain d = { list = made.list }; add(i32(d.list[7])); } test();", "5 5 5 | ", 0);
    //three of these do not fit on the stack
    expect_end("struct whole { box[20000] list; } box[20000] made; func get(i32 n) -> whole { made[7].f := new file(n); return { list <- made }; } func test() { whole a = get(1); whole b = get(2); a = get(3); b <- a; add(9); } test();", "1 2 9 3 | ");
}

TEST(large_value_programs, destructor_releases_the_source_of_a_move) {
    constexpr std::string_view types = "struct killer { i32 id; destructor() { add(id); if (id == 1) { owner := null; } } } struct item { owned ref killer k; i32 n; } ";
    constexpr std::string_view fill = "owner.list[0].k := new { id = 4 }; owner.list[1].k := new { id = 5 }; owner.list[2].k := new { id = 6 }; owner.list[0].n = 7; a[2].k := new { id = 1 }; ";
    constexpr std::string_view show = "add(9); add(a[0].n); add(a[0].k.id); add(owner :== null ? 1 : 0);";

    for (const std::string_view count : {"3", "100000"}) {
        const std::string source = std::format("{}struct holder {{ item[{}] list; destructor() {{ add(50); }} }} owned ref holder owner; item[{}] a; item[{}] b; bool c = true; owner := new holder(); {}", types, count, count, count, fill);

        //through a parameter, through the owner itself, and in one of two branches
        expect_end(source + "func move(ref holder h) { a <- h.list; } move(owner); " + std::string(show), "1 50 9 7 4 1 | 6 5 4 ");
        expect_end(source + "a <- owner.list; " + std::string(show), "1 50 9 7 4 1 | 6 5 4 ");
        expect_end(source + "func move(ref holder h) { a <- c ? h.list : b; } move(owner); " + std::string(show), "1 50 9 7 4 1 | 6 5 4 ");
        expect_end(source + "func move(ref holder h) { a <- c ? b : h.list; } move(owner); add(9); add(a[0].n); add(owner :== null ? 1 : 0);", "1 50 6 5 4 9 0 1 | ");
        //the declaration
        expect_end(std::format("{}struct holder {{ item[{}] list; }} owned ref holder owner; bool c = true; func set() {{ if (c) {{ a[2].k := new {{ id = 1 }}; }} }} owner := new holder(); owner.list[0].k := new {{ id = 4 }}; set(); item[{}] a <- owner.list; add(9); add(a[0].k.id);", types, count, count), "1 9 4 | 4 ");
        //an element of a dynamic array
        expect_end(std::format("struct killer {{ i32 id; destructor() {{ add(id); if (id == 1) {{ rows := null; }} }} }} struct item {{ owned ref killer k; }} owned item[][{0}] rows; item[{0}] a; i32 n = 2; rows := item[n][{0}]; rows[1][0].k := new {{ id = 4 }}; rows[0][0].k := new {{ id = 5 }}; a[2].k := new {{ id = 1 }}; func move(item[][{0}] r) {{ a <- r[1]; }} move(rows); add(9); add(a[0].k.id);", count), "1 5 9 4 | 4 ");
    }
}

TEST(large_value_programs, destructor_releases_the_target_of_a_move) {
    //the destructor of 3 releases the object with the target, which has all new elements by then
    constexpr std::string_view types = "struct killer { i32 id; destructor() { add(id); if (id == 3) { owner := null; } } } struct item { owned ref killer k; i32 n; } ";
    constexpr std::string_view fill = "b[0].k := new { id = 4 }; b[1].k := new { id = 5 }; b[2].k := new { id = 6 }; owner.list[0].k := new { id = 1 }; owner.list[1].k := new { id = 2 }; owner.list[2].k := new { id = 3 }; ";
    constexpr std::string_view show = "add(9); add(owner :== null ? 1 : 0);";

    for (const std::string_view count : {"3", "100000"}) {
        const std::string source = std::format("{}struct holder {{ item[{}] list; destructor() {{ add(50); }} }} owned ref holder owner; item[{}] b; bool c = true; owner := new holder(); {}", types, count, count, fill);

        expect_end(source + "func move(ref holder h) { h.list <- b; } move(owner); " + std::string(show), "3 50 6 5 4 2 1 9 1 | ");
        expect_end(source + "owner.list <- b; " + std::string(show), "3 50 6 5 4 2 1 9 1 | ");
        expect_end(source + "func move(ref holder h) { h.list <- c ? b : h.list; } move(owner); " + std::string(show), "3 50 6 5 4 2 1 9 1 | ");
        //a field of `this`, and a struct that contains the array
        expect_end(std::format("{}struct whole {{ item[{}] list; }} struct holder {{ whole w; destructor() {{ add(50); }} func set(whole x) {{ w <- x; }} func set_list() {{ w.list <- b; }} }} owned ref holder owner; item[{}] b; owner := new holder(); b[0].k := new {{ id = 4 }}; owner.w.list[1].k := new {{ id = 3 }}; owner.w.list[0].k := new {{ id = 1 }}; owner.set_list(); add(9);", types, count, count), "3 50 4 1 9 | ");
        //an element of a dynamic array
        expect_end(std::format("struct killer {{ i32 id; destructor() {{ add(id); if (id == 3) {{ rows := null; }} }} }} struct item {{ owned ref killer k; }} owned item[][{0}] rows; item[{0}] b; i32 n = 1; rows := item[n][{0}]; b[0].k := new {{ id = 4 }}; b[1].k := new {{ id = 5 }}; rows[0][0].k := new {{ id = 1 }}; rows[0][2].k := new {{ id = 3 }}; func move(item[][{0}] r) {{ r[0] <- b; }} move(rows); add(9);", count), "3 5 4 1 9 | ");
    }
}

TEST(large_value_programs, large_array_in_an_object_that_the_target_owns) {
    //without a destructor, the release of the old value can also free the object
    expect_end("struct tree { i32 id; owned ref trees next; } struct trees { tree[100000] list; } tree[100000] a; a[1].next := new trees(); a[1].next.list[0].id = 3; a[1].next.list[99999].id = 4; a <- a[1].next.list; add(a[0].id); add(a[99999].id); add(a[1].next :== null ? 1 : 0);", "3 4 1 | ");
}

TEST(large_value_programs, program_ends_while_a_block_is_in_use) {
    constexpr std::string_view start = "i32 zero = 0; struct ender { i32 id; destructor() { add(id); if (id == 1) {\n";
    constexpr std::string_view rest = " } } } struct item { owned ref ender e; } struct outer { item[N] list; } item[N] made; func get() -> outer { made[0].e := new { id = 2 }; return { list <- made }; } outer a; a.list[5].e := new { id = 1 }; a = get(); add(9);";

    expect_large_end(join(start, join("id = 1 / zero;", rest)), "1 main.shade:3: An integer is divided by zero. | ");
    expect_large_end(join(start, join("exit 3;", rest)), "1 | ");
    //in the value itself
    expect_large_end(join(plain, "plain a; func fail() -> plain { exit 3; } a = fail(); add(9);"), "| ");
}
