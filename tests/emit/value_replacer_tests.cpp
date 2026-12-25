//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <format>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(value_replacer, new_object) {
    //the argument, null in the variable, the release of the old object, and only then the new one
    expect_code("struct node { i32 value; constructor(i32 v) { value = v; } }\nfunc test(owned ref node a) {\na := new node(a.value); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:3
    %6 = offset_address %5, 0
    %7 = load i32 %6, 0
    %8 = load address %3, 0
    %9 = constant address 0
    store address %3, 0, %9
    call_runtime free_block, %8 at 0:3
    %10 = constant i64 4
    %11 = call_runtime allocate, %10 at 0:3
    %12 = constant address 0
    %13 = not_equal address %11, %12
    branch %13, block 1, block 2

  block 1:
    call 0, %11, %7 at 0:3
    jump block 2

  block 2:
    %14 = constant i64 4
    store address %3, 0, %11
    store i64 %3, 8, %14
    %15 = slot_address 0
    %16 = load address %15, 0
    call_runtime free_block, %16 at 0:3
    return
)");
}

TEST(value_replacer, null) {
    expect_code("struct point { }\nfunc test(ref point p, owned ref point a) {\na := null; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 1
    %7 = load address %6, 0
    %8 = constant address 0
    store address %6, 0, %8
    call_runtime free_block, %7 at 0:3
    %9 = slot_address 1
    %10 = load address %9, 0
    call_runtime free_block, %10 at 0:3
    return
)");
}

TEST(value_replacer, moved_object) {
    expect_code("struct node { owned ref node next; }\nfunc test(ref node a) {\na.next <- a.next.next; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:3
    %5 = offset_address %4, 0
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:3
    %8 = offset_address %7, 0
    %9 = load address %8, 0
    check_null %9 at 0:3
    %10 = offset_address %9, 0
    %11 = load address %10, 0
    %12 = constant i64 16
    clear_memory %10, %12
    %13 = constant i64 16
    %14 = slot_address 1
    call_runtime start_watch, %14, %5 at 0:3
    %15 = load address %5, 0
    %16 = constant address 0
    store address %5, 0, %16
    %17 = function_address 2
    %18 = constant i64 1
    call 3, %15, %17, %18 at 0:3
    %19 = slot_address 1
    %20 = call_runtime end_watch, %19 at 0:3
    check %20, target_released at 0:3
    store address %5, 0, %11
    store i64 %5, 8, %13
    return
)");
}

TEST(value_replacer, struct_value) {
    expect_code("struct file { destructor() { } }\nfunc test(ref file a) {\na = file { }; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:3
    %5 = slot_address 1
    %6 = slot_address 2
    %7 = function_address 3
    %8 = constant i64 1
    call 4, %6, %7, %8 at 0:3
    return
)");
}

TEST(value_replacer, moved_struct_value) {
    expect_code("struct file { i32 x; destructor() { } }\nfunc test(file a, file b) {\na <- b; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    %3 = constant bool true
    store bool %2, 0, %3
    %4 = slot_address 1
    %5 = constant i64 4
    copy_memory %4, %1, %5
    %6 = slot_address 0
    %7 = constant bool false
    store bool %6, 0, %7
    %8 = slot_address 2
    %9 = constant i64 4
    copy_memory %8, %0, %9
    %10 = constant i64 4
    copy_memory %0, %4, %10
    %11 = function_address 3
    %12 = constant i64 1
    call 4, %8, %11, %12 at 0:3
    %13 = slot_address 0
    %14 = load bool %13, 0
    branch %14, block 1, block 2

  block 1:
    %15 = function_address 3
    %16 = constant i64 1
    call 4, %1, %15, %16 at 0:3
    jump block 2

  block 2:
    %17 = function_address 3
    %18 = constant i64 1
    call 4, %0, %17, %18 at 0:3
    return
)");
}

TEST(value_replacer, struct_value_without_a_destructor) {
    //nobody can see the order, so the old value is released in its own place, and only the new value has a temporary one
    expect_code("struct point { } struct holder { owned ref point p; }\nfunc test(ref holder a) {\na = { p := null }; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:3
    %5 = slot_address 1
    %6 = offset_address %5, 0
    %7 = constant address 0
    %8 = constant i64 0
    store address %6, 0, %7
    store i64 %6, 8, %8
    %9 = function_address 2
    %10 = constant i64 1
    call 3, %4, %9, %10 at 0:3
    %11 = constant i64 16
    copy_memory %4, %5, %11
    return
)");
}

TEST(value_replacer, value_of_an_owner) {
    //`=` changes the object, so the owner keeps the same one
    const auto code = emitted_source("struct file { destructor() { } } func test(owned ref file a) { a = file { }; }").describe_code("test");

    EXPECT_FALSE(code.contains("constant address 0")) << code;
}

TEST(value_replacer, release_has_the_line_of_the_operator) {
    //the declaration is on line 3, the operators are on line 5 and 8, and the end of the block is on line 10
    const auto code = emitted_source("struct file { destructor() { } } func make() -> file { return { }; }\nfunc test() {\nfile a; owned ref file b;\na\n=\nmake();\nb\n:=\nnull;\n}").describe_code("test");

    EXPECT_TRUE(code.contains(" at 0:5\n")) << code;
    EXPECT_TRUE(code.contains(" at 0:8\n")) << code;
}

namespace {
    /// The number of times that the assignment releases something. The variable `a` belongs to a module, and `b` and `h` to the function.
    size_t count_releases(const std::string_view assignment) {
        const emitted_source source(std::format("struct point {{ }} struct made {{ constructor() {{ }} }} struct file {{ destructor() {{ }} }} struct holder {{ owned ref point p; owned ref made m; owned ref file f; owned file[] l; }} holder a; owned ref file v; func test(ref holder h) {{ owned ref file b; b := new file(); }} func other(ref holder h, owned ref file b) {{\n{} }}", assignment));
        const auto code = source.describe_code("other");
        size_t count = 0;

        //the parameter `b` is also released on the second line
        for (size_t position = code.find(" at 0:2\n"); position != std::string::npos; position = code.find(" at 0:2\n", position + 1)) {
            const auto line = code.substr(code.rfind('\n', position) + 1, position - code.rfind('\n', position));
            count += line.contains("free_block") || line.contains("    call ") ? 1 : 0;
        }

        return count;
    }
}

TEST(value_replacer, releases_what_other_code_has_stored) {
    constexpr size_t parameter_count = 1;

    //a local variable cannot be reached
    EXPECT_EQ(count_releases("b := new file { };"), 1 + parameter_count);
    EXPECT_EQ(count_releases("v := new file { };"), 2 + parameter_count);
    EXPECT_EQ(count_releases("h.f := new file { };"), 2 + parameter_count);
    EXPECT_EQ(count_releases("h.l := { file { } };"), 2 + parameter_count);
    EXPECT_EQ(count_releases("h.f <- b;"), 2 + parameter_count);
    //no other code runs
    EXPECT_EQ(count_releases("h.p := new point { };"), 1 + parameter_count);
    EXPECT_EQ(count_releases("h.f := null;"), 1 + parameter_count);
    //the constructor is a call as well
    EXPECT_EQ(count_releases("h.m := new made();"), 3 + parameter_count);
}

TEST(value_replacer, target_that_can_be_released) {
    //the address of the target is watched from the release of the old object until the new one is stored
    expect_code("struct file { destructor() { } } struct holder { owned ref file f; }\nfunc test(ref holder h, owned ref file b) {\nh.f <- b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:3
    %8 = offset_address %7, 0
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = constant address 0
    store address %9, 0, %11
    %12 = constant i64 0
    %13 = slot_address 2
    call_runtime start_watch, %13, %8 at 0:3
    %14 = load address %8, 0
    %15 = constant address 0
    store address %8, 0, %15
    %16 = function_address 3
    %17 = constant i64 1
    call 4, %14, %16, %17 at 0:3
    %18 = slot_address 2
    %19 = call_runtime end_watch, %18 at 0:3
    check %19, target_released at 0:3
    %20 = load address %8, 0
    store address %8, 0, %10
    store i64 %8, 8, %12
    %21 = function_address 3
    %22 = constant i64 1
    call 4, %20, %21, %22 at 0:3
    %23 = slot_address 1
    %24 = load address %23, 0
    %25 = function_address 3
    %26 = constant i64 1
    call 4, %24, %25, %26 at 0:3
    return
)");
}

TEST(value_replacer, target_is_only_watched_if_it_can_be_released) {
    const auto is_watched = [](const std::string_view assignment) {
        const auto code = emitted_source(std::format("struct point {{ i32 x; }} struct made {{ constructor() {{ }} }} struct pair {{ made m; }} struct file {{ destructor() {{ }} }} struct holder {{ owned ref point p; owned ref made m; owned ref pair q; owned ref file f; owned point[] points; owned file[] files; func set() {{ f := new file {{ }}; }} }} holder a; owned ref file v; owned ref holder o; func other(ref holder h, holder[] items, owned ref file b, bool c) {{ holder local; {} }}", assignment)).describe_code("other");
        EXPECT_EQ(code.contains("start_watch"), code.contains("end_watch"));

        return code.contains("start_watch");
    };

    EXPECT_TRUE(is_watched("h.f := new file { };"));
    EXPECT_TRUE(is_watched("h.f <- b;"));
    EXPECT_TRUE(is_watched("h.f := c ? new file { } : null;"));
    EXPECT_TRUE(is_watched("o.f := new file { };"));
    EXPECT_TRUE(is_watched("items[0].f := new file { };"));
    EXPECT_TRUE(is_watched("h.m := new made();"));
    EXPECT_TRUE(is_watched("h.files := file[2];"));
    EXPECT_TRUE(is_watched("h.files := { file { } };"));
    //nothing is stored after the release
    EXPECT_FALSE(is_watched("h.f := null;"));
    EXPECT_FALSE(is_watched("h.f := c ? null : null;"));
    //a variable always exists
    EXPECT_FALSE(is_watched("b := new file { };"));
    EXPECT_FALSE(is_watched("v := new file { };"));
    EXPECT_FALSE(is_watched("a.f := new file { };"));
    EXPECT_FALSE(is_watched("local.f := new file { };"));
    //no destructor or constructor runs in between
    EXPECT_FALSE(is_watched("h.p := new point { x = 1 };"));
    EXPECT_FALSE(is_watched("h.points := point[2];"));
    EXPECT_FALSE(is_watched("h.q := new pair { m = made() };"));
    EXPECT_TRUE(is_watched("h.q := new pair();"));
}

TEST(value_replacer, target_with_a_function_value) {
    //its type does not tell what is released, so it counts as a type with a destructor that can own anything
    const auto is_watched = [](const std::string_view assignment) {
        const auto code = emitted_source(std::format("struct holder {{ owned ref func() f; ref func() g; }} holder a; func make() -> owned ref func() {{ return null; }} func other(ref holder h, (owned ref func())[] items, bool c) {{ holder local; {} }}", assignment)).describe_code("other");
        EXPECT_EQ(code.contains("start_watch"), code.contains("end_watch"));

        return code.contains("start_watch");
    };

    EXPECT_TRUE(is_watched("h.f := () { };"));
    EXPECT_TRUE(is_watched("h.f <- make();"));
    EXPECT_TRUE(is_watched("h.f := c ? () { } : null;"));
    EXPECT_TRUE(is_watched("items[0] := () { };"));
    EXPECT_FALSE(is_watched("h.f := null;"));
    EXPECT_FALSE(is_watched("a.f := () { };"));
    EXPECT_FALSE(is_watched("local.f <- make();"));
    EXPECT_FALSE(is_watched("h.g := () { };"));
}

TEST(value_replacer, target_is_watched_if_the_old_object_can_own_it) {
    //no destructor or constructor can run here
    const auto is_watched = [](const std::string_view assignment) {
        const auto code = emitted_source(std::format("struct node {{ owned ref node next := null; i32 v; func set() {{ next := null; }} }} struct branch {{ owned branch[] branches; owned ref branch[2] pair; }} struct first {{ owned ref second s; owned ref point p; }} struct second {{ owned third[] t; }} struct third {{ first f; }} struct lists {{ owned ref lists[] all; }} struct outer {{ node inner; owned ref point p; }} struct point {{ i32 x; }} struct user {{ ref node n; owned ref point p; }} node variable; func other(ref node n, node[] nodes, ref branch b, ref first f, ref lists l, ref outer o, ref user u, owned ref node given, bool c) {{ node local; owned ref node owner; {} }}", assignment)).describe_code("other");
        EXPECT_EQ(code.contains("start_watch"), code.contains("end_watch"));

        return code.contains("start_watch");
    };

    EXPECT_TRUE(is_watched("n.next := new node { v = 1 };"));
    EXPECT_TRUE(is_watched("n.next <- given;"));
    EXPECT_TRUE(is_watched("n.next <- n.next.next;"));
    EXPECT_TRUE(is_watched("n.next := c ? new node { v = 1 } : null;"));
    EXPECT_TRUE(is_watched("nodes[0].next := new node { v = 1 };"));
    EXPECT_TRUE(is_watched("b.branches := branch[2];"));
    EXPECT_TRUE(is_watched("b.pair[1] := new branch();"));
    EXPECT_TRUE(is_watched("b.branches[0].branches := branch[2];"));
    EXPECT_TRUE(is_watched("l.all[0] := new lists();"));
    EXPECT_TRUE(is_watched("l.all := owned ref lists[2];"));
    //through other types, and as a part of another struct
    EXPECT_TRUE(is_watched("f.s := new second();"));
    EXPECT_TRUE(is_watched("f.s.t := third[2];"));
    EXPECT_TRUE(is_watched("f.s.t[0].f.s := new second();"));

    //the old object owns nothing, or never the object that contains the target
    EXPECT_FALSE(is_watched("f.p := new point { x = 1 };"));
    EXPECT_FALSE(is_watched("o.p := new point { x = 1 };"));
    EXPECT_FALSE(is_watched("u.p := new point { x = 1 };"));
    //a `node` can own a `node`, but never the `outer` around this one
    EXPECT_FALSE(is_watched("o.inner.next := new node { v = 1 };"));
    //nothing is stored after the release
    EXPECT_FALSE(is_watched("n.next := null;"));
    //a variable always exists
    EXPECT_FALSE(is_watched("owner := new node { v = 1 };"));
    EXPECT_FALSE(is_watched("local.next := new node { v = 1 };"));
    EXPECT_FALSE(is_watched("variable.next <- given;"));
}

TEST(value_replacer, target_that_the_old_object_can_own) {
    //no other code can give the field another object, so nothing is released after the store
    expect_code("struct node { owned ref node next; }\nfunc test(ref node n) {\nn.next := new node(); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:3
    %5 = offset_address %4, 0
    %6 = slot_address 1
    call_runtime start_watch, %6, %5 at 0:3
    %7 = load address %5, 0
    %8 = constant address 0
    store address %5, 0, %8
    %9 = function_address 2
    %10 = constant i64 1
    call 3, %7, %9, %10 at 0:3
    %11 = constant i64 16
    %12 = call_runtime allocate, %11 at 0:3
    %13 = constant address 0
    %14 = not_equal address %12, %13
    branch %14, block 1, block 2

  block 1:
    %15 = constant i64 16
    clear_memory %12, %15
    jump block 2

  block 2:
    %16 = constant i64 16
    %17 = slot_address 1
    %18 = call_runtime end_watch, %17 at 0:3
    check %18, target_released at 0:3
    store address %5, 0, %12
    store i64 %5, 8, %16
    return
)");
}

TEST(value_replacer, field_of_this_that_the_old_object_can_own) {
    const auto code = emitted_source("struct node { owned ref node next; owned ref node[2] others; func set() { next := new node(); } func set_this() { this.next := new node(); } func set_other() { others[1] := new node(); } } func use(ref node n) { n.set(); n.set_this(); n.set_other(); }");

    for (const auto *const name : {"node::set", "node::set_this", "node::set_other"}) {
        EXPECT_TRUE(code.describe_code(name).contains("start_watch")) << name;
    }
}

TEST(value_replacer, instance_that_the_old_object_can_own) {
    const auto code = emitted_source("struct node<T> { T value; owned ref node<T> next; func set() { next := new node<T>(); } } func test(ref node<i32> n, ref node<u8> m) { n.next := new node<i32>(); m.set(); }");

    EXPECT_TRUE(code.describe_code("test").contains("start_watch"));
    EXPECT_TRUE(code.describe_code("node<u8>::set").contains("start_watch"));
}
