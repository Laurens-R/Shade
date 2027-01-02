//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `order` gets a digit for each destructor that runs, in the order in which they run. A second release of the same value adds a digit too many.
    constexpr std::string_view common = R"(
i32 order;
func add(i32 id) { order = order * 10 + id; }
struct file { i32 id; constructor(i32 i) { id = i; } destructor() { add(id); } }
struct part { i32 id; destructor() { add(id); } }
struct holder { owned ref file f; }
struct node { i32 id; owned ref node next; destructor() { add(id); } }
)";

    /// Runs the declarations and then `test`, of which the order of the destructors becomes the exit code. No block may be left.
    void expect_order(const std::string_view source, const int32_t code) {
        expect_all_released(std::string(common) + std::string(source) + "\ntest();\nexit order;", code);
    }

    void expect_result(const std::string_view source, const int32_t code) {
        expect_all_released(std::string(common) + std::string(source) + "\nexit test();", code);
    }
}

TEST(move_programs, numbers_and_references) {
    expect_result(R"(
struct point { i32 x; i32 y; ref i32 r; ptr i32 p; }
func test() -> i32 {
    i32 a = 5; i32 b <- a; a = 7;
    point s = { x = 3, y = 4, r := b, p := b };
    i32 c <- s.x;
    s.y <- s.y;
    ref i32 r <- s.r; ptr i32 p <- s.p;
    if (s.x != 0 || s.y != 4 || s.r !== null || s.p !== null) { return 1; }
    r = 6; p[0] += 1;
    i32[3] items = { 1, 2, 3 };
    items[0] <- items[2];
    c <- items[1];
    return a * 1000 + b * 100 + c * 10 + items[0] + items[1] + items[2];
})", 7723);
}

TEST(move_programs, conversion_of_a_moved_value) {
    expect_result(R"(
struct point { i32 x; i8 y; }
func take(i64 a) -> i64 { return a; }
func test() -> i32 {
    point p = { x = 3, y = 4 };
    i64 a <- p.x; i64 b <- p.y; i32 zeros = p.x + p.y;
    p = { x = 5, y = 6 };
    i64 c = take(<- p.x); i64 d <- i64(p.y); bool e = true;
    i64 f <- e ? p.y : p.x;
    return i32(a * 1000 + b * 100 + c * 10 + d) + (p.x + p.y + zeros) * 10000 + i32(f - 6) * 100000;
})", 3456);
}

TEST(move_programs, structs_and_arrays_without_a_release) {
    expect_result(R"(
struct point { i32 x; i32 y = 7; }
struct made { i32 x; constructor() { x = 9; } }
struct line { point a; point[2] b; made m; }
func test() -> i32 {
    line l = { a = { x = 1, y = 2 }, b = { { x = 3 }, { x = 4 } }, m = made() };
    l.m.x = 5;
    point p <- l.a; point q <- l.b[1]; made m <- l.m; point[2] r <- l.b;
    line k <- l;
    l = { a = { x = 8 }, b = { { x = 1 }, { x = 1 } }, m = made() };
    l.a <- l.a; l.m <- l.m;
    return p.x * 100000 + q.x * 10000 + m.x * 1000 + k.m.x * 100 + (k.a.y + k.b[1].y + r[1].y - 21) * 100 + r[0].x * 10 + l.a.x - k.a.x - k.b[0].x;
})", 145938);
}

TEST(move_programs, structs_that_move_directly) {
    //in the last value, each digit is a place that keeps its value or gets its default value
    expect_result(R"(
struct point { i64 x; i64 y = 7; }
struct large { i64 a; i64 b; i64 c; i64 d; i64 e = 2; }
struct entry { point p; large l; }
point first = { x = 1, y = 2 };
point second = { x = 3, y = 4 };
func swap(ref entry a, ref entry b) { point p <- a.p; a.p <- b.p; b.p <- p; large l <- a.l; a.l <- b.l; b.l <- l; }
func move(point[] items, u64 target, u64 source) { items[target] <- items[source]; }
func test() -> i32 {
    first <- second;
    if (first.x != 3 || first.y != 4 || second.x != 0 || second.y != 7) { return 1; }
    first <- first;
    if (first.x != 3 || first.y != 4) { return 2; }

    point[3] items = { { x = 1, y = 1 }, { x = 2, y = 2 }, { x = 3, y = 3 } };
    move(items, 1, 1);
    if (items[1].x != 2 || items[1].y != 2) { return 3; }
    move(items, 0, 2);
    if (items[0].x != 3 || items[0].y != 3 || items[2].x != 0 || items[2].y != 7) { return 4; }

    entry a = { p = { x = 5, y = 6 }, l = { a = 1, b = 2, c = 3, d = 4, e = 5 } };
    entry b = { p = { x = 8, y = 9 }, l = { a = 6, b = 7, c = 8, d = 9, e = 1 } };
    swap(a, b);
    if (a.p.x != 8 || b.p.y != 6 || a.l.a != 6 || a.l.e != 1 || b.l.c != 3 || b.l.e != 5) { return 5; }
    swap(a, a);
    if (a.p.x != 8 || a.p.y != 9 || a.l.d != 9 || a.l.e != 1) { return 6; }

    point local = { x = 4, y = 4 };
    local <- local;
    local <- items[1];
    return i32(local.x * 1000 + local.y * 100 + items[1].x * 10 + items[1].y);
})", 2207);
}

TEST(move_programs, local_variables) {
    expect_order("func test() { file a = file(1); file b = file(2); file c <- a; add(9); }", 912);
    expect_order("func test() { owned ref file a := new file(1); owned ref file b := new file(2); owned ref file c <- a; add(9); }", 912);
    expect_order("func test() { file[2] a = { file(1), file(2) }; { file[2] b <- a; } add(9); }", 219);
    expect_order("func test() { holder a = { f := new file(1) }; holder b <- a; a = { f := new file(2) }; add(b.f.id); }", 112);
}

TEST(move_programs, arguments) {
    expect_order(R"(
func take(file a, owned ref file b) { add(9); }
func test() { file a = file(1); owned ref file b := new file(2); take(<- a, <- b); add(8); a = file(3); b := new file(4); take(file(5), <- b); })", 92189453);
    //the last argument is released first
    expect_order(R"(
struct s { file a; owned ref file b; constructor(file x, owned ref file y) { a <- x; b <- y; } }
func test() { file a = file(1); owned ref file b := new file(2); owned ref s c := new s(<- a, <- b); s d = s(file(3), new file(4)); add(9); })", 94321);
}

TEST(move_programs, results) {
    expect_order(R"(
func make(i32 i) -> file { file other = file(9); file a = file(i); return a; }
func make_object(i32 i) -> owned ref file { owned ref file a := new file(i); owned ref file other := new file(8); return a; }
func pass(file a) -> file { return a; }
func pass_object(owned ref file a) -> owned ref file { return a; }
func pass_array(file[2] a) -> file[2] { return a; }
func test() { file a = pass(make(1)); owned ref file b := null; b <- pass_object(make_object(2)); file[2] c = pass_array({ file(3), file(4) }); add(7); })", 9874321);
}

TEST(move_programs, conditional_result) {
    expect_order(R"(
func choose(file a, file b, bool c) -> file { return c ? a : b; }
func choose_object(owned ref file a, bool c) -> owned ref file { owned ref file b := new file(4); return c ? a : c ? null : b; }
func test() { file a = choose(file(1), file(2), true); add(9); owned ref file b <- choose_object(new file(3), false); add(8); })", 293841);
}

TEST(move_programs, conditional_move) {
    expect_order(R"(
func test() { for (i32 i = 0; i < 2; ++i) { file a = file(1); file b = file(2); { file c <- i == 0 ? a : b; } add(9); } })", 192291);
    expect_order(R"(
func test() { for (i32 i = 0; i < 2; ++i) { owned ref file a := new file(1); owned ref file b <- i == 0 ? a : new file(2); add(9); b := i == 0 ? null : new file(3); } })", 919231);
    expect_result("func test() -> i32 { i32[2] a = { 1, 2 }; bool c = true; i32 b <- c ? a[0] : a[1]; ref i32[2] r = { a[0], a[1] }; ref i32 s <- c ? r[1] : r[0]; s = 5; return b * 1000 + a[0] * 100 + a[1] * 10 + (r[1] :== null ? 1 : 0); }", 1051);
}

TEST(move_programs, move_on_one_path) {
    expect_order(R"(
func run(bool c) { file a = file(1); owned ref file b := new file(2); if (c) { file d <- a; owned ref file e <- b; add(3); } add(9); }
func test() { run(true); run(false); })", 3219921);
}

TEST(move_programs, variable_gets_a_new_value) {
    expect_order(R"(
func run(bool c) { file a = file(1); if (c) { file b <- a; } a = file(2); add(9); a = file(3); }
func test() { run(true); run(false); })", 19231923);
}

TEST(move_programs, moves_in_loops) {
    expect_order(R"(
func test() { file a = file(1); for (i32 i = 2; i < 5; ++i) { file b <- a; if (i == 4) { break; } a = file(i); } add(9); })", 1239);
    expect_order(R"(
func test() { owned ref file a := new file(1); i32 i = 1; while (true) { ++i; owned ref file b <- a; if (i == 4) { return; } if (i == 3) { a := null; continue; } a := new file(i); } })", 12);
    expect_order(R"(
func test() { for (i32 i = 1; i < 5; ++i) { file a = file(i); if (i == 2) { continue; } file b <- a; if (i == 3) { return; } add(9); } })", 9123);
}

TEST(move_programs, move_to_itself) {
    expect_order(R"(
func test() { file a = file(1); a <- a; owned ref file b := new file(2); b <- b; holder c = { f := new file(3) }; c.f <- c.f; file[2] d = { file(4), file(5) }; d <- d; add(c.f.id); })", 354321);
    //what is left behind in an element is a normal value, so its destructor runs
    expect_order("func test() { part[2] a = { { id = 1 }, { id = 2 } }; add(9); a[0] <- a[0]; }", 9021);
}

TEST(move_programs, zero_value_is_left_behind) {
    expect_order(R"(
struct made { i32 id; owned ref file f; constructor() { id = 7; } destructor() { add(id); } }
struct whole { made a; part b; holder c; }
func test() {
    whole w = { a = made(), b = { id = 2 }, c = { f := new file(3) } };
    w.a.id = 1;
    made a <- w.a; part b <- w.b; holder c <- w.c;
    if (w.a.id != 7 || w.b.id != 0 || w.c.f !== null) { add(9); }
    w.b.id = 8;
    add(5);
})", 532187);
    expect_order("struct made { i32 id; constructor() { id = 7; } destructor() { add(id); } } func test() { made[2] a = { made(), made() }; a[0].id = 1; a[1] <- a[0]; add(9); }", 7917);
}

TEST(move_programs, lists) {
    expect_order(R"(
struct whole { file a; owned ref file b; holder[2] c; owned ref file[2] d; }
func test() {
    file a = file(1); owned ref file b := new file(2); holder c = { f := new file(3) }; owned ref file d := new file(5);
    whole w = { a <- a, b <- b, c = { <- c, { f := new file(4) } }, d = { <- d, new file(6) } };
    owned ref whole x := new { a = file(7), b <- w.b, c <- w.c, d <- w.d };
})", 6543271);
}

TEST(move_programs, module_variables_without_a_release) {
    expect_result(R"(
struct point { i32 x = 3; }
struct made { i32 x; constructor() { x = 4; } }
i32 a = 1; point b = { x = 5 }; made c = made(); ref i32 d := order;
func take() -> i32 { i32 e <- a; point f <- b; made g <- c; ref i32 h <- d; return e * 100 + f.x * 10 + g.x; }
c.x = 6;
i32 first = take();
i32 second = take();
i32 last <- first;
func get() -> i32 { return first; }
func test() -> i32 { return last * 1000 + second + (get() + (d :== null ? 0 : 1)) * 1000000; })", 156034);
}

TEST(move_programs, linked_list) {
    expect_order(R"(
func push(ref node list, i32 id) { owned ref node added := new { id = id, next <- list.next }; list.next <- added; }
func insert_after(ref node n, i32 id) { n.next := new { id = id, next <- n.next }; }
func remove_after(ref node n) { n.next <- n.next.next; }
func reverse(ref node list) {
    owned ref node rest <- list.next;
    owned ref node result;
    while (rest !== null) { owned ref node next <- rest.next; rest.next <- result; result <- rest; rest <- next; }
    list.next <- result;
}
func test() {
    node list = { id = 9, next := null };
    push(list, 4); push(list, 3); push(list, 1);
    insert_after(list.next, 2);
    remove_after(list.next.next);
    reverse(list);
})", 39421);
}

TEST(move_programs, list_that_takes_its_own_rest) {
    expect_order("func test() { owned ref node a := new { id = 1, next := new { id = 2, next := new { id = 3, next := null } } }; a <- a.next; add(9); a <- a.next; add(8); a <- a.next; add(a :== null ? 7 : 6); }", 192837);
}

TEST(move_programs, variable_that_is_passed_on_and_gets_the_result) {
    //`n` is null while the function runs, so nothing is released before the result is stored
    expect_all_released(std::string(common) + R"(
func same(owned ref file f) -> owned ref file { add(5); return f; }
func other(owned ref file f) -> owned ref file { return new file(f.id + 1); }
func test() { owned ref file n := new file(1); n <- same(<- n); add(6); n <- other(<- n); add(7); }
test();
exit order;)", 56172);
}

TEST(move_programs, moved_value_in_a_result_that_is_not_used) {
    expect_order("func same(file a) -> file { return a; } func test() { file a = file(1); file b = file(2); same(<- a); add(5); }", 152);
}

TEST(move_programs, swap) {
    expect_order(R"(
func swap<T>(ref T a, ref T b) { T c <- a; a <- b; b <- c; }
func test() {
    file a = file(1); file b = file(2); file c <- a; a <- b; b <- c;
    owned ref file d := new file(3); owned ref file e := new file(4); owned ref file f <- d; d <- e; e <- f;
    holder[2] g = { { f := new file(5) }, { f := new file(6) } }; owned ref file h <- g[0].f; g[0].f <- g[1].f; g[1].f <- h;
    add(9);
})", 9563412);
}

TEST(move_programs, generic_code) {
    expect_order(R"(
struct stack<T> { T[3] items; i32 count; func push(T value) { items[count] <- value; ++count; } func pop() -> T { --count; T value <- items[count]; return value; } }
func test() {
    stack<owned ref file> a; a.push(new file(1)); a.push(new file(2)); { owned ref file f <- a.pop(); } add(9);
    stack<holder> b; b.push({ f := new file(3) }); { holder h = b.pop(); } add(8);
    stack<i32> c; c.push(5); c.push(6); add(c.pop());
})", 293861);
}

TEST(move_programs, method_that_replaces_this) {
    expect_order(R"(
struct s { i32 id; owned ref file f; constructor(i32 i) { id = i; f := new file(i + 1); } func replace() { this = s(3); add(9); } destructor() { add(id); } }
func test() { s a = s(1); a.replace(); owned ref s b := new s(5); b = s(7); })", 129567834);
}

TEST(move_programs, no_memory_for_an_object_with_owned_arguments) {
    //only the objects of the arguments fit
    expect_all_released(std::string(common) + R"(
struct large { i64[8] numbers; owned ref file b; constructor(file a, owned ref file x, i32 i, holder c, file[2] d) { b <- x; add(9); } destructor() { add(9); } }
func test() { owned ref file b := new file(2); owned ref large l := new large(file(1), <- b, 5, { f := new file(3) }, { file(4), file(5) }); add(l :== null ? 7 : 8); }
test();
exit order;)", 543217, 40);
}

TEST(move_programs, no_memory_when_replacing) {
    //the old object is released before the memory for the new one is asked, so there is only room for one
    expect_all_released(std::string(common) + "func test() { owned ref file a := new file(1); a := new file(a.id + 1); add(a :== null ? 8 : 9); a <- new file(3); } test(); exit order;", 1923, 8);
    expect_all_released(std::string(common) + "func test() { owned ref file a := new file(1); owned ref file b := new file(2); add(b :== null ? 8 : 9); a <- b; add(a :== null ? 8 : 9); } test(); exit order;", 818, 8);
}

TEST(move_programs, local_arrays) {
    expect_order("func test() { holder[2] a = { { f := new file(1) }, { f := new file(2) } }; holder[2] b = { { f := new file(3) }, { f := new file(4) } }; b <- a; add(9); }", 43921);
    expect_order("func test() { owned ref file[2] a = { new file(1), new file(2) }; owned ref file[2] b = { new file(3), new file(4) }; b <- a; add(9); }", 43921);
    //the variable that was moved has a flag, so nothing of it is released
    expect_order("func test() { part[2] a = { { id = 1 }, { id = 2 } }; part[2] b = { { id = 3 }, { id = 4 } }; b <- a; add(9); a = { { id = 5 }, { id = 6 } }; }", 4392165);
    expect_order("func test() { part[2] a = { { id = 1 }, { id = 2 } }; part[2] b <- a; a <- b; add(9); }", 921);
    expect_order("func test() { part[2] a = { { id = 1 }, { id = 2 } }; a <- a; add(9); }", 921);
}

TEST(move_programs, arrays_that_are_moved_on_one_path) {
    constexpr std::string_view source = "func move(bool c) { part[2] a = { { id = 1 }, { id = 2 } }; part[2] b = { { id = 3 }, { id = 4 } }; part[2] d = { { id = 5 }, { id = 6 } }; d <- c ? a : b; add(9); }";

    expect_order(std::string(source) + " func test() { move(true); }", 6592143);
    expect_order(std::string(source) + " func test() { move(false); }", 6594321);
    expect_order("func make() -> part[2] { return { { id = 1 }, { id = 2 } }; } func move(bool c) { part[2] b = { { id = 3 }, { id = 4 } }; part[2] d = { { id = 5 }, { id = 6 } }; d <- c ? make() : b; add(9); } func test() { move(true); }", 6592143);
    //the target was moved before, so it has no old elements
    expect_order("func take(part[2] p) { } func move(bool c) { part[2] a = { { id = 1 }, { id = 2 } }; part[2] b = { { id = 3 }, { id = 4 } }; if (c) { take(<- b); } b <- a; add(9); } func test() { move(true); }", 43921);
    expect_order("func take(part[2] p) { } func move(bool c) { part[2] a = { { id = 1 }, { id = 2 } }; part[2] b = { { id = 3 }, { id = 4 } }; if (c) { take(<- b); } b <- a; add(9); } func test() { move(false); }", 43921);
}

TEST(move_programs, arrays_in_arrays_and_structs) {
    expect_order("func move(part[][2] a, i32 i, i32 j) { a[i] <- a[j]; } func test() { part[2][2] a = { { { id = 1 }, { id = 2 } }, { { id = 3 }, { id = 4 } } }; move(a, 0, 1); add(9); }", 2190043);
    //what is left behind in each element is a normal value, so its destructor runs
    expect_order("func move(part[][2] a, i32 i, i32 j) { a[i] <- a[j]; } func test() { part[2][2] a = { { { id = 1 }, { id = 2 } }, { { id = 3 }, { id = 4 } } }; add(9); move(a, 1, 1); }", 9004321);
    expect_order(R"(
struct whole { part a; part[2] list; part b; }
func test() {
    whole x = { a = { id = 1 }, list = { { id = 2 }, { id = 3 } }, b = { id = 4 } };
    whole y = { a = { id = 5 }, list = { { id = 6 }, { id = 7 } }, b = { id = 8 } };
    y <- x;
})", 87654321);
    //the elements are complete structs if these have a destructor themselves
    expect_order(R"(
struct whole { part[2] list; destructor() { add(9); } }
func test() {
    whole x = { list = { { id = 1 }, { id = 2 } } };
    whole y = { list = { { id = 3 }, { id = 4 } } };
    y <- x;
})", 943921);
}

TEST(move_programs, moved_array_leaves_the_default_values_behind) {
    expect_order(R"(
struct whole { i32 id = 3; i32[2] size = { 4, 5 }; holder[2] list; owned part[] more := { { id = 7 } }; }
func move(ref whole a, ref whole b) { b.list <- a.list; }
struct outer { whole w; }
func take(ref outer a, ref outer b) { b.w <- a.w; }
func test() {
    outer a; outer b;
    a.w.id = 1; a.w.size[1] = 2; a.w.list[1].f := new file(1); a.w.more[0].id = 2; b.w.list[0].f := new file(6);
    take(a, b);
    if (a.w.id == 3 && a.w.size[1] == 5 && a.w.list[1].f :== null && a.w.more[0].id == 7 && b.w.id == 1 && b.w.size[1] == 2) { add(9); }
})", 769217);
}

TEST(move_programs, large_local_arrays) {
    //there is no room for a third array on the stack
    expect_result("func test() -> i32 { holder[20000] a; holder[20000] b; a[0].f := new file(1); a[19999].f := new file(2); b[0].f := new file(3); b <- a; return order * 100 + b[0].f.id * 10 + b[19999].f.id; }", 312);
    expect_result("func test() -> i32 { i32[80000] a; i32[80000] b; a[79999] = 5; b <- a; return b[79999]; }", 5);
    expect_result("struct point { i32 x; } struct item { owned ref point p; } func test() -> i32 { item[20000] a; item[20000] b; a[19999].p := new { x = 5 }; b[0].p := new { x = 6 }; b <- a; b <- b; return b[19999].p.x + (b[0].p :== null ? 0 : 1); }", 5);
}

TEST(move_programs, array_in_an_object_that_the_target_owns) {
    //the release of the last old element also frees the object with the array that is moved
    constexpr std::string_view source = "struct holder_of_trees { tree[2] list; } ";
    constexpr std::string_view statements = "func test() { tree[2] a; a[0].id = 1; a[1].id = 2; a[1].next := new { list = { { id = 3, next := null }, { id = 4, next := null } } }; a <- a[1].next.list; add(a[0].id); add(a[1].id); }";

    expect_order("struct tree { i32 id; owned ref holder_of_trees next; } " + std::string(source) + std::string(statements), 34);
    expect_order("struct tree { i32 id; owned ref holder_of_trees next; destructor() { add(id); } } " + std::string(source) + std::string(statements), 20013443);
}

TEST(move_programs, array_without_a_zero_value_in_a_constructor) {
    expect_order("struct whole { file[2] list; constructor(file[2] l) { list <- l; } } func test() { file[2] a = { file(1), file(2) }; whole w = whole(<- a); add(9); }", 921);
}
