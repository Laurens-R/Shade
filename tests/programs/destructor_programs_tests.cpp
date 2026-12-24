//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `order` gets a digit for each destructor that runs, in the order in which they run.
    constexpr std::string_view common = R"(
i32 order;
func add(i32 id) { order = order * 10 + id; }
struct file { i32 id; constructor(i32 i) { id = i; } destructor() { add(id); } }
struct holder { owned ref file f; }
)";

    /// Runs the declarations and then `test`, of which the result becomes the exit code. No block may be left.
    void expect_order(const std::string_view source, const int32_t code) {
        expect_all_released(std::string(common) + std::string(source) + "\ntest();\nexit order;", code);
    }
}

TEST(destructor_programs, variables) {
    expect_order("func test() { file a = file(1); file b = file(2); { file c = file(3); } file d = file(4); }", 3421);
}

TEST(destructor_programs, block_of_module_level_statements) {
    expect_order("func test() { }\n{ file a = file(1); owned ref file b := new file(2); }", 21);
}

TEST(destructor_programs, destructor_runs_before_the_fields) {
    expect_order(R"(
struct part { file a; file b; constructor(i32 i) { a = file(i); b = file(i + 1); } destructor() { add(a.id + b.id); } }
struct whole { file first; part middle; file last; constructor() { first = file(1); middle = part(2); last = file(4); } destructor() { add(9); } }
func test() { whole w = whole(); })", 945321);
}

TEST(destructor_programs, fixed_arrays) {
    expect_order(R"(
func test() { file[2][2] a = { { file(1), file(2) }, { file(3), file(4) } }; file[3] b = { file(5), file(6), file(7) }; })", 7654321);
    expect_order(R"(
struct pair { file a; i32 x; file b; constructor(i32 i) { a = file(i); b = file(i + 1); } destructor() { add(9); } }
struct whole { pair[2] pairs; file c; constructor() { c = file(5); pairs = { pair(1), pair(3) }; } }
func test() { whole w = whole(); })", 5943921);
}

TEST(destructor_programs, array_of_owned_objects) {
    expect_order("func test() { owned ref file[3] a = { new file(1), null, new file(3) }; add(a[2].id); }", 331);
    expect_order("struct whole { owned ref file[2] files; } func test() { owned ref whole a := new { files = { new file(1), new file(2) } }; owned ref whole b := new whole(); }", 21);
}

TEST(destructor_programs, objects_that_own_objects) {
    expect_order(R"(
struct inner { file f; constructor() { f = file(1); } destructor() { add(2); } }
struct middle { owned ref inner i; file f; constructor() { i := new inner(); f = file(3); } destructor() { add(4); } }
struct outer { owned ref middle m; owned ref file f; constructor() { m := new middle(); f := new file(5); } destructor() { add(6); } }
func test() { owned ref outer o := new outer(); })", 654321);
}

TEST(destructor_programs, null_in_an_owned_field) {
    expect_order("struct node { owned ref node next; destructor() { add(1); } } func test() { owned ref node a := new { next := new { next := null } }; owned ref node b; node c; holder d; holder e = { f := new file(2) }; }", 2111);
}

TEST(destructor_programs, zero_value_has_a_destructor) {
    expect_order(R"(
struct s { i32 x = 3; destructor() { add(x); } }
struct t { s a; i32 y; destructor() { add(4 + y); } }
func test() { t a; owned ref t b := new t(); s[2] c; t d = { a = { }, y = 1 }; })", 53334343);
}

TEST(destructor_programs, struct_without_fields) {
    expect_order("struct s { destructor() { add(1); } } func test() { s a; s[3] b; owned ref s c := new s(); }", 11111);
}

TEST(destructor_programs, return_and_break_out_of_nested_blocks) {
    expect_order(R"(
func find(i32 stop) -> i32 {
    file a = file(1);
    for (i32 i = 0; i < 3; ++i) {
        file b = file(2);
        while (true) {
            owned ref file c := new file(3);
            { file d = file(4); if (i == stop) { return b.id; } }
            break;
        }
        if (i == 0) { continue; }
        file e = file(5);
    }
    return 0;
}
func test() { add(find(1)); })", 43243212);
}

TEST(destructor_programs, result_is_calculated_before_the_release) {
    expect_order("func get() -> i32 { file a = file(1); return order + a.id; } func test() { i32 r = get(); add(r); }", 11);
}

TEST(destructor_programs, parameters) {
    expect_order(R"(
func take(file a, owned ref file b, holder c, file[2] d) { file e = file(6); if (order == 0) { return; } add(9); }
func test() { take(file(1), new file(2), { f := new file(3) }, { file(4), file(5) }); add(7); })", 6543217);
}

TEST(destructor_programs, parameters_of_a_method_and_a_constructor) {
    expect_order(R"(
struct s { i32 x; constructor(file a, i32 y) { x = a.id + y; } func take(file a) -> i32 { return x + a.id; } destructor() { add(x); } }
func test() { s a = s(file(1), 2); add(a.take(file(4))); })", 1473);
}

TEST(destructor_programs, result_goes_to_the_caller) {
    expect_order(R"(
func make(i32 i) -> file { file a = file(i + 1); return file(i); }
func make_holder() -> holder { return { f := new file(5) }; }
func make_object() -> owned ref holder { return new { f := new file(6) }; }
func pass() -> file { return make(1); }
func test() { file a = pass(); holder b = make_holder(); owned ref holder c <- make_object(); file d = make(3); })", 243651);
}

TEST(destructor_programs, conditional) {
    expect_order(R"(
struct place { ref place self; constructor() { self := this; } destructor() { add(self :== this ? 1 : 2); } }
func make(bool c) -> file { return c ? file(3) : file(4); }
func test() { bool c = order == 0; file a = c ? file(5) : file(6); file b = make(!c); place d = c ? place() : place(); holder[2] e = { c ? holder { f := null } : { f := new file(8) }, { f := c ? new file(7) : null } }; })", 7145);
}

TEST(destructor_programs, constructor_that_ends_early) {
    expect_order(R"(
struct s { owned ref file a; owned ref file b; constructor(bool c) { a := new file(1); if (c) { return; } this.b := new file(2); } }
func test() { s x = s(true); s y = s(false); owned ref s z := new s(true); })", 1211);
}

TEST(destructor_programs, generic_struct_with_an_owned_field) {
    expect_order(R"(
struct box<T> { owned ref T value; T other; destructor() { add(8); } }
func test() { box<file> a = { value := new file(1), other = file(2) }; owned ref box<holder> b := new { value := new { f := new file(3) }, other = { f := null } }; box<i32> c = { value := null, other = 5 }; })", 883821);
}

TEST(destructor_programs, destructor_that_creates_objects) {
    expect_order(R"(
struct s { owned ref file f; destructor() { owned ref holder h := new { f := new file(2) }; file g = file(3); if (f.id == 1) { return; } add(9); } }
struct t { owned ref s a; owned ref file b; }
func test() { owned ref t x := new { a := new { f := new file(1) }, b := new file(4) }; s y = { f := new file(1) }; })", 3214321);
}

TEST(destructor_programs, destructor_with_early_exits) {
    expect_order(R"(
struct s { i32 n; destructor() { file a = file(1); for (i32 i = 0; i < 5; ++i) { file b = file(2); if (i == n) { return; } if (i == 1) { break; } } add(7); } }
func test() { s a = { n = 0 }; s b = { n = 4 }; })", 227121);
}

TEST(destructor_programs, destructor_uses_its_fields_and_owner) {
    expect_order(R"(
struct part { ref whole owner; destructor() { add(owner.x); } }
struct whole { i32 x; owned ref part p; constructor() { x = 1; p := new { owner := this }; } destructor() { x = 2; } }
func test() { owned ref whole a := new whole(); whole b = whole(); })", 22);
}

TEST(destructor_programs, recursive_objects) {
    expect_order(R"(
struct tree { i32 id; owned ref tree left; owned ref tree right; destructor() { add(id); } }
func test() { owned ref tree t := new { id = 1, left := new { id = 2, left := new { id = 3, left := null, right := null }, right := new { id = 4, left := null, right := null } }, right := new { id = 5, left := null, right := null } }; })", 15243);
}

TEST(destructor_programs, no_memory_for_the_owner) {
    //only the inner object fits, so the destructor of the outer one does not run
    expect_all_released(std::string(common) + R"(
struct large { i64[4] numbers; owned ref file f; file g; destructor() { add(9); } }
func test() -> bool { owned ref large a := new { numbers = { 1, 2, 3, 4 }, f := new file(1), g = file(2) }; add(3); return a :== null; }
if (!test()) { exit 1; }
exit order;)", 213, 40);
}

TEST(destructor_programs, no_memory_for_the_inner_object) {
    expect_all_released(std::string(common) + R"(
struct outer { owned ref holder h; destructor() { add(h :== null ? 1 : 2); } }
func test() { outer a = { h := new { f := new file(3) } }; owned ref holder b := new holder(); if (b :== null) { add(4); } }
test();
exit order;)", 341, 18);
}

TEST(destructor_programs, runtime_error_in_a_destructor) {
    constexpr std::string_view source = R"(
i32 zero;
struct s { i32 x; destructor() {
x = 1 / zero; } }
struct t { owned ref s a; }
)";

    expect_runtime_error(std::string(source) + "func main() { s a; }", "main.shade:4: An integer is divided by zero.");
    expect_runtime_error(std::string(source) + "func main() { owned ref t a := new { a := new s() }; }", "main.shade:4: An integer is divided by zero.");
}

TEST(destructor_programs, exit_in_a_destructor) {
    expect_run(std::string(common) + R"(
struct s { owned ref file a; owned ref file b; destructor() { exit 7; } }
func test() { file f = file(1); owned ref s x := new { a := new file(1), b := new file(2) }; }
test();
exit 1;)", "exit code 7");
}

TEST(destructor_programs, object_is_released_in_each_pass) {
    expect_all_released(R"(
i32 count;
struct s { i64[2] x; owned ref s next; destructor() { ++count; } }
func test() { for (i32 i = 0; i < 1000; ++i) { owned ref s a := new { next := new s() , x = { 1, 2 } }; if (a.next :== null) { exit 99; } s[3] b; } }
test();
exit count;)", 5000, 68);
}

TEST(destructor_programs, deep_recursion_of_destructors) {
    const std::string_view source = "struct s { destructor() {\nowned ref s a := new s(); } }\nfunc main() {\ns b; }";

    EXPECT_TRUE(describe_run(source, true).contains("There is no room left for another call."));
    EXPECT_TRUE(describe_run(source, false).contains("There is no room left for another call."));
}

TEST(destructor_programs, foreach_refers_to_the_elements) {
    expect_order("func test() { file[2] a = { file(1), file(2) }; foreach (ref file f in a) { file b = file(f.id + 2); if (f.id == 2) { break; } } }", 3421);
    expect_order("func test() { owned ref file[2] a = { new file(1), new file(2) }; foreach (ref file f in a) { add(f.id); } }", 1221);
    EXPECT_TRUE(describe_run(std::string(common) + "func test() { file[2] a = { file(1), file(2) }; foreach (file f in a) { } }", true).starts_with("compile errors:"));
    EXPECT_TRUE(describe_run(std::string(common) + "func test() { owned ref file[2] a = { new file(1), new file(2) }; foreach (owned ref file f in a) { } }", true).starts_with("compile errors:"));
}

TEST(destructor_programs, called_by_name) {
    EXPECT_TRUE(describe_run(std::string(common) + "func test() { file a = file(1); a.destructor(); }", true).starts_with("compile errors:"));
}

TEST(destructor_programs, elements_and_fields_are_used_in_place) {
    expect_order(R"(
func change(ref file f) { f.id++; }
func test() { holder[2] a = { { f := new file(1) }, { f := new file(3) } }; change(a[0].f); a[1].f.id += 2; ref file b := a[1].f; b.id++; owned ref file[2] c = { null, new file(7) }; change(c[1]); })", 862);
}

TEST(destructor_programs, constant_and_inferred_variables) {
    expect_order("func test() { const file a = file(1); var b = file(2); var c := new file(3); const file[2] d = { file(4), file(5) }; }", 54321);
}

TEST(destructor_programs, replacing_an_object) {
    expect_order(R"(
func make(i32 i) -> owned ref file { add(8); return new file(i); }
func test() {
    owned ref file a := new file(1); a := new file(a.id + 1); add(9); a <- make(3); add(9); a <- new file(4); add(9); a := null; add(7); a := null;
})", 198293947);
}

TEST(destructor_programs, old_object_is_destroyed_before_the_new_one_is_made) {
    expect_order(R"(
struct s { i32 id; constructor(i32 i, i32 k) { id = i; add(k); } destructor() { add(id); } }
func get(i32 i) -> i32 { add(i); return i; }
func test() { owned ref s a := new s(1, 1); a := new s(3, get(4)); s b = s(5, 6); b = s(7, get(8)); })", 1414688573);
}

TEST(destructor_programs, conditional_replacement) {
    expect_order(R"(
func make(i32 i) -> owned ref file { add(8); return new file(i); }
func test() { for (i32 i = 0; i < 3; ++i) { owned ref file a := new file(1); a <- i == 0 ? new file(2) : i == 1 ? null : make(3); add(9); } })", 192198193);
}

TEST(destructor_programs, replacing_a_struct_value) {
    expect_order(R"(
func make(i32 i) -> file { return file(i); }
func test() { file a = file(1); a = file(a.id + 1); add(9); a = make(3); file[2] b = { file(4), file(5) }; b = { file(6), file(7) }; add(9); b[0] = file(8); })", 1925496783);
    expect_order(R"(
func test() { holder a = { f := new file(1) }; a = { f := new file(2) }; add(9); a.f := new file(3); a <- { f <- a.f }; add(8); ref holder r := a; r = { f := null }; add(7); owned ref file b := new file(4); b = file(5); })", 19283745);
}

TEST(destructor_programs, replacing_fields_and_elements) {
    expect_order(R"(
struct whole { file a; owned ref file b; owned ref file[2] c; func change(i32 i) { a = file(i); this.b := new file(i + 1); c[1] := null; } }
func test() { whole w = { a = file(1), b := new file(2), c = { new file(3), new file(4) } }; w.change(5); add(9); w.c[0] <- w.b; w.a = file(7); })", 12493567);
}

TEST(destructor_programs, destructor_that_uses_the_replaced_owner) {
    //null is stored before the object is released
    expect_order(R"(
struct s { i32 id; ref t place; destructor() { add(id); add(place.o :== null ? 1 : 2); } }
struct t { owned ref s o; }
func test() { t a; a.o := new { id = 3, place := a }; a.o := new { id = 4, place := a }; a.o := null; add(7); a.o := new { id = 8, place := a }; owned ref s b := new { id = 9, place := a }; a.o <- b; a.o.id = 0; a.o := null; })", 314178101);
}

TEST(destructor_programs, destructor_that_uses_the_replaced_struct) {
    //the new value is stored before the old one is released in another place
    expect_order(R"(
struct s { i32 id; ref s place; destructor() { add(id); add(place.id); } }
func test() { s a = { id = 1, place := null }; a.place := a; s b = { id = 2, place := a }; a <- b; add(9); a.place := a; a = { id = 3, place := a }; add(9); })", 12923933);
}

TEST(destructor_programs, constructor_that_calls_a_method_before_the_assignment) {
    expect_order(R"(
struct s { owned ref file a; file b; part c; constructor() { b = file(1); fill(2); a := new file(3); add(9); b = file(4); c = { id = 5 }; add(8); } func fill(i32 i) { a := new file(i); } }
struct part { i32 id = 7; destructor() { add(id); } }
func test() { s x = s(); add(6); })", 291786543);
}

TEST(destructor_programs, field_without_a_zero_value) {
    //whether there is an old value depends on the path
    expect_order(R"(
struct s { file a; constructor(i32 i) { if (i == 1) { a = file(1); } else { a = file(2); } add(9); if (i == 1) { a = file(3); } add(8); } }
func test() { { s x = s(1); } { s y = s(2); } })", 9183982);
    expect_order(R"(
struct s { file a; constructor(i32 n) { i32 i = 0; while (true) { ++i; this.a = file(i); if (i == n) { break; } } add(9); } }
func test() { { s x = s(1); } s y = s(3); })", 911293);
    expect_order(R"(
struct s { file a; constructor(bool c) { if (c) { a = file(1); add(9); return; } file b = file(2); a <- b; add(8); } }
func test() { { s x = s(true); } s y = s(false); })", 9182);
}

TEST(destructor_programs, field_without_a_zero_value_that_is_replaced_through_this) {
    //`this` can only be used after the assignment of `a`, so there is always an old value
    expect_order("struct s { file a; constructor(i32 c) { a = file(c); fill(); } func fill() { a = file(2); } } func test() { s x = s(1); }", 12);
    expect_order("struct s { file a; constructor(bool c) { a = file(3); if (c) { this = s(false); } } } func test() { s x = s(true); }", 33);
}

namespace {
    /// The destructor of a `link` changes the owner that is being released: it clears every field and element, through a reference.
    constexpr std::string_view owner_that_is_changed = R"(
struct link { i32 id; ref owner place; destructor() { add(id); place.clear(); } }
struct owner { owned ref link one; owned ref link[2] fixed; owned ref link[] many; owned link[] values;
    func clear() { one := null; fixed[0] := null; fixed[1] := null; many := null; values := null; } }
)";

    void expect_order_with_owner(const std::string_view statements, const int32_t code) {
        expect_order(std::string(owner_that_is_changed) + "func test() { " + std::string(statements) + " }", code);
    }
}

TEST(destructor_programs, destructor_that_changes_the_struct_that_is_released) {
    expect_order_with_owner("owner a; a.one := new { id = 1, place := a };", 1);
    expect_order_with_owner("owner a; a.fixed[0] := new { id = 1, place := a }; a.fixed[1] := new { id = 2, place := a };", 21);
    expect_order_with_owner("owner a; a.many := { new link { id = 1, place := a }, new link { id = 2, place := a } };", 21);
    expect_order_with_owner("owner a; a.values := { { id = 1, place := a }, { id = 2, place := a } };", 21);
    //the first destructor also releases the objects of the fields before it
    expect_order_with_owner("owner a; a.one := new { id = 1, place := a }; a.fixed[0] := new { id = 2, place := a }; a.values := { { id = 3, place := a } };", 312);
}

TEST(destructor_programs, destructor_that_changes_the_object_that_is_released) {
    expect_order_with_owner("owned ref owner a := new owner(); a.one := new { id = 1, place := a }; a := null; add(9);", 19);
    expect_order_with_owner("owned ref owner a := new owner(); a.fixed[1] := new { id = 1, place := a }; a := new owner(); add(9);", 19);
    expect_order_with_owner("owned ref owner a := new owner(); a.many := { new link { id = 1, place := a } };", 1);
    expect_order_with_owner("owned owner[] a := owner[2]; a[0].one := new { id = 1, place := a[0] }; a[1].one := new { id = 2, place := a[0] }; add(9);", 921);
}

TEST(destructor_programs, destructor_that_changes_the_struct_that_is_replaced) {
    expect_order_with_owner("owner a; a.one := new { id = 1, place := a }; a = { one := null, fixed = { null, null }, many := null, values := null }; add(9);", 19);
    expect_order_with_owner("owner a; a.values := { { id = 1, place := a } }; a = owner(); add(9);", 19);
    expect_order_with_owner("owner[2] a; a[0].one := new { id = 1, place := a[0] }; a[0] = owner(); add(9);", 19);
}

TEST(destructor_programs, destructor_that_changes_an_element_that_is_released) {
    expect_order(R"(
struct link { i32 id; ref row place; destructor() { add(id); place.items[0] := null; place.items[1] := null; } }
struct row { owned ref link[2] items; }
func test() { row[2] a; a[1].items = { new link { id = 1, place := a[0] }, new link { id = 2, place := a[1] } }; a[0].items[0] := new { id = 3, place := a[1] }; })", 213);
}

TEST(destructor_programs, object_that_is_stored_in_a_released_field_is_left_over) {
    constexpr std::string_view source = "i32 count; struct link { i32 id; ref owner place; destructor() { ++count; if (id == 1) { place.one := new { id = 2, place := null }; } } } struct owner { owned ref link one; } func test() { owner a; a.one := new { id = 1, place := a }; } test(); exit count;";

    expect_run(source, "exit code 1, and 1 blocks are left", {.is_all_released_before_exit = true});
}

namespace {
    /// The destructor adds the `id` of what is in the replaced place, and can store an object there.
    constexpr std::string_view struct_that_is_replaced = R"(
struct part { i32 id; ref part place; owned ref file kept; destructor() { add(id); if (place !== null) { add(place.id); if (id == 1) { place.kept := new file(7); } } } }
func make(i32 id, ref part place) -> part { return { id = id, place := place, kept := null }; }
)";

    void expect_replaced_order(const std::string_view source, const int32_t code) {
        expect_order(std::string(struct_that_is_replaced) + std::string(source), code);
    }
}

TEST(destructor_programs, new_struct_value_is_stored_before_the_old_one_is_released) {
    //the old value 1 sees the new value 2 and stores the file 7 in it, which is released with the new value
    expect_replaced_order("func test() { part a = make(1, null); a.place := a; a = make(2, null); add(9); }", 12927);
    expect_replaced_order("func test() { part a = make(1, null); a.place := a; part b = make(2, null); a <- b; add(9); }", 12927);
    expect_replaced_order("struct whole { part p; } func test() { whole w = { p = make(1, null) }; w.p.place := w.p; w.p = make(2, null); add(9); }", 12927);
    expect_replaced_order("struct whole { part p; } func test() { whole w = { p = make(1, null) }; w.p.place := w.p; w = { p = make(2, null) }; add(9); }", 12927);
    expect_replaced_order("func test() { part[2] a = { make(3, null), make(1, null) }; a[1].place := a[1]; a[1] = make(2, null); add(9); }", 129273);
    expect_replaced_order("func test() { part[2] a = { make(3, null), make(1, null) }; a[1].place := a[0]; a = { make(4, null), make(5, null) }; add(9); }", 1439547);
    expect_replaced_order("func test() { owned part[] a := { make(1, null) }; a[0].place := a[0]; a[0] = make(2, null); add(9); }", 12927);
    //`=` changes the object of an owner, and a reference refers to the same place
    expect_replaced_order("func test() { owned ref part a := new part { id = 1, place := null, kept := null }; a.place := a; a = make(2, null); add(9); }", 12927);
    expect_replaced_order("func test() { part a = make(1, null); a.place := a; ref part r := a; r = make(2, null); add(9); }", 12927);
    expect_replaced_order("func change(part p) { p.place := p; p = make(2, null); add(9); } func test() { change(make(1, null)); }", 12927);
}

TEST(destructor_programs, new_struct_value_is_calculated_from_the_old_one) {
    expect_replaced_order("func test() { part a = make(1, null); a.kept := new file(3); a = { id = a.id + 3, place := null, kept <- a.kept }; add(9); }", 1943);
}

TEST(destructor_programs, replaced_struct_with_a_flag) {
    //a variable that was moved has no old value
    expect_replaced_order("func take(part p) { } func change(bool c) { part a = make(1, null); a.place := a; if (c) { a.place := null; take(<- a); add(8); } a = make(2, null); add(9); } func test() { change(false); }", 12927);
    expect_replaced_order("func take(part p) { } func change(bool c) { part a = make(1, null); a.place := a; if (c) { a.place := null; take(<- a); add(8); } a = make(2, null); add(9); } func test() { change(true); }", 1892);
    expect_replaced_order("func take(part p) { } func test() { part a = make(3, null); for (i32 i = 4; i < 6; ++i) { take(<- a); a = make(i, null); } add(9); }", 3495);
    //a variable that is moved to itself keeps its value
    expect_replaced_order("func test() { part a = make(1, null); a.place := a; a <- a; add(9); a.place := null; }", 91);
}

TEST(destructor_programs, replaced_field_of_a_constructor) {
    //the first value replaces nothing, also if that depends on the path
    constexpr std::string_view types = "struct value { i32 id; ref value place; constructor(i32 i, ref value p) { id = i; place := p; } destructor() { add(id); if (place !== null) { add(place.id); } } }\n";

    expect_order(std::string(types) + "struct s { value v; constructor() { v = value(1, null); } } func test() { s x = s(); add(9); }", 91);
    expect_order(std::string(types) + "struct s { value v; constructor() { v = value(1, null); v.place := v; v = value(2, null); add(8); } } func test() { s x = s(); add(9); }", 12892);
    expect_order(std::string(types) + "struct s { value v; constructor(bool c) { if (c) { v = value(1, null); v.place := v; } else { v = value(3, null); } v = value(2, null); add(8); } } func test() { s x = s(true); add(9); }", 12892);
}

TEST(destructor_programs, no_memory_for_an_object_with_a_struct_that_a_destructor_changes) {
    //the struct is released in its temporary place, to which `place` still refers
    constexpr std::string_view source = R"(
ref owner place;
struct link { i32 id; destructor() { add(id); place.one := null; } }
struct owner { owned ref link one; constructor() { one := new link { id = 1 }; place := this; } }
struct with_list { owner o; i64[8] rest; }
struct with_constructor { owner o; i64[8] rest; constructor(owner p) { add(8); } }
)";

    expect_all_released(std::string(common) + std::string(source) + "func test() { owned ref with_list a := new { o = owner(), rest = { 0, 0, 0, 0, 0, 0, 0, 0 } }; add(a :== null ? 5 : 6); }\ntest();\nexit order;", 15, 40);
    expect_all_released(std::string(common) + std::string(source) + "func test() { owned ref with_constructor a := new with_constructor(owner()); add(a :== null ? 5 : 6); }\ntest();\nexit order;", 15, 40);
}
