//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

//strings in structs, arrays and variables of modules. See /docs/compiler/code-generation/strings.md#strings-inside-other-types.
namespace {
    /// `make` gives a text that is made while the program runs. All texts in the tests have two characters, so `check` first makes new ones in the memory of those that have been released. A text that was released too early is then another one.
    constexpr std::string_view common = R"(
i32 count;
func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); }
func fill() { string a = make("##"); string b = make("##"); string c = make("##"); string d = make("##"); string e = make("##"); string f = make("##"); }
func check(bool b) { count = b ? count + 1 : -1000; }
func check(const ref string s, string text) { fill(); check(s == text); }
struct person { string name; i32 id = 0; }
struct couple { person first; string home; person second; }
struct team { person[2] members; string[2] names; }
struct user { string name = "u0"; i32 id = 5; string other = null; }
struct named { string name; string second; constructor(string s) { name = s; second = s; name = name + ""; } }
func make_person(string s) -> person { return { name = make(s), id = 7 }; }
func make_couple(string a, string b, string c) -> couple { return { first = make_person(a), home = make(b), second = make_person(c) }; }
func make_team(string a, string b) -> team { return { members = { make_person(a), make_person(b) }, names = { make(a), make(b) } }; }
func make_list(string a, string b) -> owned string[] { return { make(a), make(b) }; }
func make_pair(string a, string b) -> string[2] { return { make(a), make(b) }; }
func same(person p) -> person { return p; }
func same(string[2] p) -> string[2] { return p; }
func refer(ref person p) -> ref person { return p; }
func change(person p) -> i32 { p.name = make("cc"); p = make_person("dd"); return p.id; }
)";

    /// Every `check` in the statements must hold, and the number of them must be this one. No block may be left. The statements are run in a function, and as those of a module, so that the variables are released by the end function.
    void expect_checks(const std::string_view declarations, const std::string_view statements, const int32_t count, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        const std::string start = std::string(common) + std::string(declarations) + "\n";
        const std::string end = std::format("if (count != {}) {{ exit 1; }}", count);
        expect_all_released(std::format("{}func test() {{ {} }}\ntest(); {}", start, statements, end), 0, memory_limit);
        expect_all_released(std::format("{}{} {}", start, statements, end), 0, memory_limit);
    }

    void expect_checks(const std::string_view statements, const int32_t count) {
        expect_checks("", statements, count);
    }

    /// The error must be at the second line.
    void expect_error(const std::string_view source, const std::string_view text, const run_options &options = {}) {
        std::string line(common);
        std::erase(line, '\n');
        expect_run(line + std::string(source), "runtime error: main.shade:2: " + std::string(text), options);
    }

    constexpr std::string_view null_error = "A value that is null is used.";
    constexpr std::string_view length_error = "The arrays do not have the same number of elements.";
    constexpr std::string_view memory_error = "There is no memory left.";
}

TEST(string_container_programs, declarations) {
    expect_checks("person p; check(p.name, null); user u; check(u.name, \"u0\"); check(u.other, null); check(u.id == 5); u = user(); check(u.name, \"u0\");", 5);
    expect_checks("person p = { name = make(\"p1\"), id = 3 }; check(p.name, \"p1\"); user u = { other = make(\"u1\") }; check(u.name, \"u0\"); check(u.other, \"u1\"); user v = { name = make(\"v1\"), id = 1 }; check(v.name, \"v1\"); check(v.other, null);", 5);
    expect_checks("person p = make_person(\"p1\"); check(p.name, \"p1\"); team t; check(t.members[1].name, null); team u = make_team(\"t1\", \"t2\"); check(u.members[1].name, \"t2\"); check(u.names[0], \"t1\");", 4);
    expect_checks("named n = named(make(\"n1\")); check(n.name, \"n1\"); check(n.second, \"n1\"); n = named(n.second); check(n.name, \"n1\"); check(n.second, \"n1\");", 4);
}

TEST(string_container_programs, copies_stay_after_the_original) {
    expect_checks("person p = make_person(\"p1\"); person q = p; p.name = make(\"p2\"); check(q.name, \"p1\"); check(p.name, \"p2\"); q.name = null; check(p.name, \"p2\"); check(q.name, null);", 4);
    expect_checks("couple a = make_couple(\"a1\", \"a2\", \"a3\"); couple b = a; a = make_couple(\"a4\", \"a5\", \"a6\"); check(b.first.name, \"a1\"); check(b.home, \"a2\"); check(b.second.name, \"a3\"); person p = b.second; b = a; check(p.name, \"a3\"); a.second = p; check(b.second.name, \"a6\"); check(a.second.name, \"a3\"); check(a.home, \"a5\");", 7);
    expect_checks("team a = make_team(\"a1\", \"a2\"); team b = a; a = make_team(\"a3\", \"a4\"); check(b.members[0].name, \"a1\"); check(b.members[1].name, \"a2\"); check(b.names[0], \"a1\"); check(b.names[1], \"a2\"); b.members = a.members; a.names = b.names; check(b.members[1].name, \"a4\"); check(a.names[1], \"a2\");", 6);
}

TEST(string_container_programs, assignment_of_itself) {
    expect_checks("person p = make_person(\"p1\"); p = p; check(p.name, \"p1\"); ref person r := p; p = r; check(p.name, \"p1\"); r = p; check(p.name, \"p1\"); p = same(p); check(p.name, \"p1\"); p.name = p.name; check(p.name, \"p1\"); p = { name = p.name, id = 1 }; check(p.name, \"p1\"); p <- p; check(p.name, \"p1\"); p <- same(<- p); check(p.name, \"p1\");", 8);
    expect_checks("team t = make_team(\"t1\", \"t2\"); t = t; check(t.members[1].name, \"t2\"); t.members[0] = t.members[1]; check(t.members[0].name, \"t2\"); t.members[1] = t.members[1]; check(t.members[1].name, \"t2\"); t.names = t.names; check(t.names[0], \"t1\"); t <- t; check(t.names[1], \"t2\"); check(t.members[0].name, \"t2\");", 6);
    //the new and the old value have the same texts
    expect_checks("struct link { string text; ref link next; }", "link last = { text = make(\"l1\"), next := null }; link first = { text = last.text, next := last }; first = first.next; check(first.text, \"l1\"); check(first.next :== null); check(last.text, \"l1\");", 3);
    expect_checks("struct chain { string text; owned chain[] next; }", "chain c = { text = make(\"c1\"), next := { { text = make(\"c2\"), next := null } } }; c.text = c.next[0].text; check(c.text, \"c2\"); c.next := null; check(c.text, \"c2\");", 2);
}

TEST(string_container_programs, assignment_through_a_reference) {
    expect_checks("person p = make_person(\"p1\"); person q = make_person(\"q1\"); ref person r := p; r = q; q = make_person(\"q2\"); check(p.name, \"q1\"); refer(p) = q; check(p.name, \"q2\"); refer(p).name = make(\"p3\"); check(p.name, \"p3\"); check(q.name, \"q2\"); person s = refer(p); p = refer(q); check(s.name, \"p3\"); check(p.name, \"q2\");", 6);
    expect_checks("person p = make_person(\"p1\"); ref string s := p.name; s = make(\"p2\"); check(p.name, \"p2\"); s += \"\"; check(p.name, \"p2\"); s = null; check(p.name, null); string[2] a = make_pair(\"a1\", \"a2\"); s := a[1]; s = a[0]; a[0] = null; check(a[1], \"a1\");", 4);
}

TEST(string_container_programs, moves) {
    expect_checks("person p = make_person(\"p1\"); person q <- p; check(q.name, \"p1\"); p = make_person(\"p2\"); check(p.name, \"p2\"); q <- p; check(q.name, \"p2\");", 3);
    //a field and an element become null
    expect_checks("couple c = make_couple(\"c1\", \"c2\", \"c3\"); string s <- c.home; check(s, \"c2\"); check(c.home, null); s <- c.first.name; check(s, \"c1\"); check(c.first.name, null); string[2] a = make_pair(\"a1\", \"a2\"); a[0] <- a[1]; check(a[0], \"a2\"); check(a[1], null); c.home <- a[0]; check(c.home, \"a2\"); check(a[0], null);", 8);
    expect_checks("team t = make_team(\"t1\", \"t2\"); person p <- t.members[1]; check(p.name, \"t2\"); check(t.members[1].name, null); t.members[1] <- p; check(t.members[1].name, \"t2\"); string[2] a <- t.names; check(a[1], \"t2\"); check(t.names[1], null);", 5);
    //only one of the ways moves the value
    expect_checks("func maybe(bool b) -> i32 { person p = make_person(\"p1\"); if (b) { person q <- p; q.name = make(\"q1\"); } fill(); return 1; }", "check(maybe(true) == 1); check(maybe(false) == 1);", 2);
}

TEST(string_container_programs, arguments_and_results) {
    expect_checks("person p = make_person(\"p1\"); check(change(p) == 7); check(p.name, \"p1\"); check(change(<- p) == 7); check(change(make_person(\"p2\")) == 7); check(change({ name = make(\"p3\"), id = 1 }) == 7);", 5);
    expect_checks("person p = same(same(make_person(\"p1\"))); check(p.name, \"p1\"); check(same(p).name, \"p1\"); check(make_person(\"p2\").name, \"p2\"); string[2] a = same(make_pair(\"a1\", \"a2\")); check(a[1], \"a2\"); check(same(a)[0], \"a1\"); check(make_pair(\"a3\", \"a4\")[1], \"a4\"); check(lengthof(make_pair(\"a3\", \"é\")[1]) == 1);", 7);
    expect_checks("couple c = { first = make_person(\"g1\"), home = make(\"g2\"), second = person() }; func get_first() -> person { return c.first; } func get_home() -> string { return c.home; } func get(ref couple a) -> couple { return a; }", "person p = get_first(); p.name = make(\"p1\"); check(c.first.name, \"g1\"); check(get_home(), \"g2\"); check(get_home(), \"g2\"); couple d = get(c); d.home = null; check(c.home, \"g2\"); check(d.first.name, \"g1\");", 5);
}

TEST(string_container_programs, results_that_can_be_a_variable) {
    //only the variable that is chosen moves out
    constexpr std::string_view declarations = "person g = { name = make(\"g1\"), id = 1 }; func choose(i32 n) -> person { person a = make_person(\"a1\"); person b = make_person(\"b1\"); return n == 0 ? a : n == 1 ? b : n == 2 ? g : make_person(\"n1\"); } func choose_list(bool c) -> string[2] { string[2] a = make_pair(\"a1\", \"a2\"); string[2] b = make_pair(\"b1\", \"b2\"); return c ? a : b; }";

    expect_checks(declarations, "check(choose(0).name, \"a1\"); check(choose(1).name, \"b1\"); check(choose(2).name, \"g1\"); check(choose(3).name, \"n1\"); check(g.name, \"g1\"); check(choose_list(true)[1], \"a2\"); check(choose_list(false)[0], \"b1\");", 7);
}

TEST(string_container_programs, conditional_values) {
    expect_checks("person a = make_person(\"a1\"); person b = make_person(\"b1\"); bool c = true; person p = c ? a : b; check(p.name, \"a1\"); p = c ? make_person(\"n1\") : b; check(p.name, \"n1\"); p = !c ? make_person(\"n1\") : b; check(p.name, \"b1\"); check((c ? a : b).name, \"a1\"); check((c ? make_person(\"n2\") : b).name, \"n2\"); check(change(c ? a : b) == 7); p = c ? p : a; check(p.name, \"b1\"); check(a.name, \"a1\"); check(b.name, \"b1\");", 9);
    expect_checks("person a = make_person(\"a1\"); person b = make_person(\"b1\"); bool c = true; person p <- c ? a : b; check(p.name, \"a1\"); string s = make(\"s1\"); string t = make(\"t1\"); s = c ? t : s; check(s, \"t1\"); a = { name = c ? s : null, id = 1 }; check(a.name, \"t1\");", 3);
}

TEST(string_container_programs, conditional_moves) {
    expect_checks("couple c = make_couple(\"c1\", \"c2\", \"c3\"); bool b = true; string s <- b ? c.home : c.first.name; check(s, \"c2\"); check(c.home, null); check(c.first.name, \"c1\"); person p <- !b ? c.first : c.second; check(p.name, \"c3\"); check(c.second.name, null); check(c.first.name, \"c1\"); p <- b ? c.first : p; check(p.name, \"c1\"); check(c.first.name, null);", 8);
}

TEST(string_container_programs, default_values_of_parameters) {
    expect_checks("func get(person p = { name = \"d1\" }, string[2] a = { \"a1\", 12 }) -> string { p.name = p.name + a[1]; return p.name; } func look(const ref person p := { name = \"d2\" }) -> string { return p.name; }", "check(get(), \"d112\"); check(get(make_person(\"p1\")), \"p112\"); check(get(), \"d112\"); check(look(), \"d2\"); check(look(make_person(\"p2\")), \"p2\");", 5);
}

TEST(string_container_programs, constants) {
    expect_checks("const person k = { name = \"k1\", id = 1 }; const string[2] list = { \"l1\", \"l2\" };", "person p = k; p.name = make(\"p1\"); check(k.name, \"k1\"); string[2] a = list; a[0] = make(\"a1\"); check(list[0], \"l1\"); check(a[1], \"l2\"); const person c = make_person(\"c1\"); p = c; check(p.name, \"c1\"); check(c.name, \"c1\");", 5);
}

TEST(string_container_programs, struct_with_a_destructor_that_is_replaced) {
    expect_checks("i32 released; struct file { string name; destructor() { fill(); released += name == \"f1\" ? 1 : 100; } }", "{ file f = { name = make(\"f1\") }; string s = f.name; f = file { name = s }; f <- file { name = f.name }; check(f.name, \"f1\"); file[2] l = { { name = s }, { name = make(\"f1\") } }; l[0] = { name = l[1].name }; owned file[] o := { { name = s } }; o := { { name = o[0].name } }; check(o[0].name, \"f1\"); } check(released == 8);", 3);
}

TEST(string_container_programs, first_values_in_a_constructor) {
    expect_checks("struct item { string a; string b = \"b0\"; person p; constructor(string s) { a = s; a = make(\"a2\"); p = make_person(\"p1\"); p.name = s; } constructor(string s, bool c) { if (c) { a = s; } else { a = make(\"a9\"); } a = a + \"\"; b = c ? s : b; } }", "item i = item(make(\"i1\")); check(i.a, \"a2\"); check(i.b, \"b0\"); check(i.p.name, \"i1\"); item j = item(i.a, true); check(j.a, \"a2\"); check(j.b, \"a2\"); i = item(\"zz\", false); check(i.b, \"b0\"); check(i.p.name, null);", 7);
    expect_checks("struct item { string[2] a; owned person[] p; owned string[] o; constructor(string s) { a = { s, make(\"a2\") }; a = { a[1], a[0] }; o := { s, a[0] }; o[0] = o[1]; p := null; } }", "item i = item(make(\"i1\")); check(i.a[0], \"a2\"); check(i.a[1], \"i1\"); check(i.o[0], \"a2\"); check(i.o[1], \"a2\");", 4);
}

TEST(string_container_programs, default_values_of_fields) {
    expect_checks("struct inner { string s = \"d1\"; string t = \"d2\"; } struct outer { inner i; inner[2] l; string[2] n = { \"d3\", 40 }; inner j = { t = \"d5\" }; }", "outer o; check(o.i.s, \"d1\"); check(o.l[1].t, \"d2\"); check(o.n[0], \"d3\"); check(o.n[1], \"40\"); check(o.j.s, \"d1\"); check(o.j.t, \"d5\"); outer p = o; o = outer(); check(p.n[0], \"d3\"); check(p.l[0].s, \"d1\"); outer q = { i = { s = null }, l = { { s = make(\"q1\") }, { t = make(\"q2\") } } }; check(q.l[0].s, \"q1\"); check(q.l[1].t, \"q2\"); check(q.i.s, null); check(q.i.t, \"d2\"); check(q.j.t, \"d5\");", 13);
}

TEST(string_container_programs, objects) {
    expect_checks("owned ref person p := new person { name = make(\"p1\"), id = 3 }; check(p.name, \"p1\"); p.name = make(\"p2\"); check(p.name, \"p2\"); person q = p; p := new person { name = q.name }; check(p.name, \"p2\"); p := null; check(q.name, \"p2\");", 4);
    expect_checks("owned ref named n := new named(make(\"n1\")); check(n.second, \"n1\"); owned ref named m <- n; n := new named(m.name); m := null; check(n.name, \"n1\"); owned ref person[2] l = { new person { name = n.name }, null }; n := null; check(l[0].name, \"n1\"); owned ref person[] d := { new person { name = make(\"d1\") } }; l[1] <- d[0]; d := null; check(l[1].name, \"d1\"); owned ref string s; s := null; check(s :== null);", 5);
    expect_checks("struct node { string s; owned ref node next := null; }", "owned ref node n := null; for (i32 i = 0; i < 3; i++) { owned ref node m := new node { s = make(i == 0 ? \"n0\" : \"n1\") }; m.next <- n; n <- m; } check(n.s, \"n1\"); check(n.next.next.s, \"n0\"); string s = n.next.next.s; n.next := null; check(s, \"n0\"); check(n.s, \"n1\");", 4);
    expect_checks("struct file { string name; destructor() { check(name, \"f1\"); } } struct shelf { string label; owned ref file f; file g; }", "{ file f = { name = make(\"f1\") }; } { owned ref file f := new file { name = make(\"f1\") }; } { shelf s = { label = make(\"s1\"), f := new file { name = make(\"f1\") }, g = { name = make(\"f1\") } }; shelf t <- s; check(t.label, \"s1\"); } check(true);", 6);
}

TEST(string_container_programs, destructor_after_the_release_of_a_text) {
    //the string that is released before the destructor of another field runs is null, not a text that is gone
    expect_checks("struct watcher { ref string s := null; destructor() { check(s == null || s == \"w1\"); fill(); } } struct box { watcher w; string s; } struct crate { string s; watcher w; }", "{ box b = { w = { s := null }, s = make(\"w1\") }; b.w.s := b.s; } { crate c = { w = { s := null }, s = make(\"w1\") }; c.w.s := c.s; } check(true);", 3);
}

TEST(string_container_programs, fixed_arrays) {
    expect_checks("string[3] a; check(a[2], null); a[1] = make(\"a1\"); a[2] = a[1]; a[1] = make(\"a2\"); check(a[2], \"a1\"); string[3] b = a; a = { make(\"a3\"), null, \"a4\" }; check(b[1], \"a2\"); check(b[2], \"a1\"); check(a[0], \"a3\"); a = b; check(a[2], \"a1\"); a = a; check(a[1], \"a2\"); check(b[0], null);", 8);
    expect_checks("string[2][2] a = { { make(\"a1\"), make(\"a2\") }, make_pair(\"a3\", \"a4\") }; a[0] = a[1]; check(a[0][1], \"a4\"); a[1][0] = make(\"a5\"); check(a[0][0], \"a3\"); string[2] r = a[1]; a = { { \"b1\", null }, { null, null } }; check(r[0], \"a5\"); check(r[1], \"a4\"); check(a[0][0], \"b1\");", 5);
    expect_checks("person[2] a = { make_person(\"a1\"), { name = make(\"a2\") } }; person p = a[1]; a[0] = p; a[1].name += \"\"; a[1] = { name = make(\"a3\"), id = 1 }; check(a[0].name, \"a2\"); check(p.name, \"a2\"); check(a[1].name, \"a3\");", 3);
}

TEST(string_container_programs, elements_as_values) {
    expect_checks("string[2] a = make_pair(\"aé\", \"b\"); check(lengthof(a[0]) == 2); check(byte_length(a[0]) == 3); check(a[0][1] == 'é'); a[1] += \"2\"; check(a[1], \"b2\"); a[1] += a[1]; check(lengthof(a[1]) == 4); a[0] = a[0] + a[1]; check(lengthof(a[0]) == 6); i32 i = 0; a[i++] += 5; check(i == 1); check(a[0][6] == '5'); a[0] = 12; check(a[0], \"12\"); a[1] = 'x'; check(lengthof(a[1]) == 1);", 10);
}

TEST(string_container_programs, dynamic_arrays) {
    expect_checks("owned string[] a := string[3]; check(a[0], null); a[0] = make(\"a1\"); a[2] = a[0]; a[0] = null; check(a[2], \"a1\"); a := { a[2], make(\"a2\") }; check(a[0], \"a1\"); check(a[1], \"a2\"); owned string[] b <- a; check(b[1], \"a2\"); a <- make_list(\"a3\", \"a4\"); check(a[1], \"a4\"); string[] r := b; r[0] = a[0]; a := null; check(b[0], \"a3\"); b[0] <- r[1]; check(b[0], \"a2\"); check(b[1], null);", 9);
    expect_checks("owned person[] a := { make_person(\"a1\"), make_person(\"a2\") }; person p = a[1]; a[1] = a[0]; a[0] = p; check(a[0].name, \"a2\"); check(a[1].name, \"a1\"); a := person[2]; check(a[1].name, null); check(p.name, \"a2\");", 4);
    expect_checks("owned string[][] a := { make_list(\"a1\", \"a2\"), null }; a[1] <- a[0]; check(a[1][0], \"a1\"); a[0] <- make_list(\"a3\", \"a4\"); check(a[0][1], \"a4\"); owned string[][2] b := { make_pair(\"b1\", \"b2\") }; b[0][0] = b[0][1]; check(b[0][0], \"b2\");", 3);
}

TEST(string_container_programs, copies_between_arrays) {
    expect_checks("owned string[] a <- make_list(\"a1\", \"a2\"); string[2] f = a; a[0] = make(\"a3\"); check(f[0], \"a1\"); a = f; f = make_pair(\"f1\", \"f2\"); check(a[0], \"a1\"); check(a[1], \"a2\"); owned string[] b <- make_list(\"b1\", \"b2\"); a = b; b := null; check(a[0], \"b1\"); a = a; check(a[1], \"b2\"); string[] r := a; a = r; check(a[0], \"b1\"); f = r; check(f[1], \"b2\"); a = make_list(\"c1\", \"c2\"); check(a[1], \"c2\"); f = make_list(\"c3\", \"c4\"); check(f[0], \"c3\"); a = { f[1], a[0] }; check(a[0], \"c4\"); check(a[1], \"c1\"); r := f; f = r; check(f[1], \"c4\");", 12);
    expect_checks("owned person[] a := { make_person(\"a1\"), make_person(\"a2\") }; person[2] f = a; a = f; a[0].name = make(\"a3\"); check(f[0].name, \"a1\"); f = a; a := null; check(f[0].name, \"a3\"); check(f[1].name, \"a2\");", 3);
    expect_checks("bool c = true; owned string[] a <- make_list(\"a1\", \"a2\"); owned string[] b <- make_list(\"b1\", \"b2\"); a = c ? b : a; b[0] = null; check(a[0], \"b1\"); string[2] f = c ? a : b; a := null; check(f[1], \"b2\"); f = !c ? a : b; check(f[0], null); check(f[1], \"b2\");", 4);
    expect_error("func main() { owned string[] a <- make_list(\"a\", \"b\"); owned string[] b := string[3];\na = b; }", length_error);
    expect_error("func main() { owned string[] a := string[3];\nstring[2] b = a; }", length_error);
    expect_error("func main() { owned string[] a; string[2] b;\na = b; }", null_error);
}

TEST(string_container_programs, foreach) {
    constexpr std::string_view array = "string[3] a = { make(\"a1\"), make(\"a1\"), make(\"a1\") }; ";

    expect_checks(std::string(array) + "foreach (string s in a) { a[0] = null; a[1] = \"a1\"; a[2] = \"a1\"; s = a[1]; check(s, \"a1\"); } foreach (const ref string s in a) { check(s == null || s == \"a1\"); } foreach (ref string s in a) { s = make(\"a2\"); } foreach (var s in a) { check(s, \"a2\"); }", 9);
    expect_checks(std::string(array) + "string last; foreach (string s in a) { last = s; if (last == null) { continue; } s += \"b\"; check(lengthof(s) == 3); break; } check(last, \"a1\"); i32 n = 0; foreach (bool b in a) { n += i32(b); } check(n == 3);", 3);
    expect_checks("owned string[] a <- make_list(\"a1\", \"a2\"); string s; foreach (string t in a) { s = t; t = null; } check(s, \"a2\"); foreach (ref string t in a) { t = s; } check(a[0], \"a2\"); foreach (string t in make_list(\"b1\", \"b1\")) { check(t, \"b1\"); }", 4);
    expect_checks("person[2] a = { make_person(\"a1\"), make_person(\"a1\") }; foreach (person p in a) { check(p.name, \"a1\"); p.name = null; } foreach (ref person p in a) { check(p.name, \"a1\"); p.name = make(\"a2\"); } foreach (const ref person p in a) { check(p.name, \"a2\"); }", 6);
    expect_checks("string[2][2] a = { make_pair(\"a1\", \"a2\"), make_pair(\"a1\", \"a2\") }; foreach (string[2] r in a) { check(r[1], \"a2\"); r[0] = null; } foreach (string[] r in a) { check(r[0], \"a1\"); } owned string[][] b := { make_list(\"b1\", \"b2\") }; foreach (string[2] r in b) { r[0] = null; check(r[1], \"b2\"); } check(b[0][0], \"b1\");", 6);
    expect_checks("string t = make(\"t1\"); ref string[2] a = { t, t }; foreach (string s in a) { check(s, \"t1\"); s = null; } foreach (ref string s in a) { check(s, \"t1\"); } check(t, \"t1\");", 5);
}

TEST(string_container_programs, temporary_values) {
    expect_checks("struct view { const ref string s; const ref person p; }", "const ref person p := make_person(\"p1\"); check(p.name, \"p1\"); const ref string s := make_person(\"p2\").name; check(s, \"p2\"); const ref string t := make_pair(\"t1\", \"t2\")[1]; check(t, \"t2\"); view v = { s := make(\"v1\"), p := make_person(\"v2\") }; check(v.s, \"v1\"); check(v.p.name, \"v2\"); for (i32 i = 0; i < 3; i++) { const ref person q := make_person(\"q1\"); check(q.name, \"q1\"); }", 8);
    expect_checks("for (i32 i = 0; make_person(\"p1\").id + i < 10; i += make_person(\"p2\").id / 7) { check(make_team(\"t1\", \"t2\").names[1], \"t2\"); } i32 n = 0; while (make_pair(\"a1\", \"a2\")[n] != \"a2\") { n++; } check(n == 1);", 4);
}

TEST(string_container_programs, generic_types) {
    constexpr std::string_view declarations = "struct pair<T> { T a; T b; constructor(T x, T y) { a = x; b <- y; } func swap() { T t <- a; a <- b; b <- t; } func get_first() -> T { return a; } } struct list<T> { owned T[] items; i32 count; func add(T item) { if (items :== null) { items := T[1]; } if (count == i32(lengthof(items))) { owned T[] more := T[lengthof(items) * 2]; for (i32 i = 0; i < count; i++) { more[i] <- items[i]; } items <- more; } items[count++] <- item; } func at(i32 i) -> ref T { return items[i]; } } func twice<T>(T t) -> T[2] { return { t, t }; } func exchange<T>(ref T a, ref T b) { T t = a; a = b; b = t; }";

    expect_checks(declarations, "pair<string> p = pair<string>(make(\"p1\"), make(\"p2\")); p.swap(); check(p.a, \"p2\"); check(p.get_first(), \"p2\"); pair<string> q = p; p.a = null; check(q.a, \"p2\"); string[2] t = twice<string>(make(\"t1\")); check(t[1], \"t1\"); string a = make(\"a1\"); string b = make(\"b1\"); exchange<string>(a, b); check(a, \"b1\"); check(b, \"a1\");", 6);
    expect_checks(declarations, "pair<person> p = pair<person>(make_person(\"p1\"), make_person(\"p2\")); p.swap(); check(p.a.name, \"p2\"); check(p.get_first().name, \"p2\"); person[2] t = twice<person>(p.b); check(t[1].name, \"p1\"); exchange<person>(p.a, t[0]); check(p.a.name, \"p1\"); check(t[0].name, \"p2\");", 5);
    expect_checks(declarations, "list<string> l; for (i32 i = 0; i < 5; i++) { l.add(make(i == 3 ? \"l3\" : \"l0\")); } check(l.at(3), \"l3\"); check(l.at(4), \"l0\"); l.at(4) = l.at(3); check(l.at(4), \"l3\"); list<person> m; for (i32 i = 0; i < 5; i++) { m.add(make_person(i == 3 ? \"l3\" : \"l0\")); } check(m.at(3).name, \"l3\"); check(m.at(0).name, \"l0\");", 5);
}

TEST(string_container_programs, variables_of_a_module) {
    //a function replaces the values before and after the first one
    constexpr std::string_view functions = "bool c = true; func set(string t) { if (c) { s = make(t); p = make_person(t); a[1] = s; l := { s, s }; } } ";

    expect_all_released(std::string(common) + std::string(functions) + "set(\"x1\"); set(\"x2\"); string s = make(\"s1\"); check(s, \"s1\"); person p = make_person(\"p1\"); check(p.name, \"p1\"); string[2] a = { s, p.name }; check(a[1], \"p1\"); owned string[] l := { a[0] }; check(l[0], \"s1\"); set(\"x3\"); check(s, \"x3\"); check(a[1], \"x3\"); check(p.name, \"x3\"); check(l[1], \"x3\"); if (count != 8) { exit 1; }", 0);
    expect_all_released(std::string(common) + std::string(functions) + "set(\"x1\"); string s; person p; string[2] a; owned string[] l; check(s, null); check(p.name, null); check(a[1], null); check(l :== null); set(\"x2\"); check(a[1], \"x2\"); if (count != 5) { exit 1; }", 0);
    expect_all_released(std::string(common) + "string first = make(\"f1\"); module m { string s = first; person p = { name = s }; } check(m::p.name, \"f1\"); m::s = null; const string k = make(\"k1\"); check(k, \"k1\"); check(first, \"f1\"); if (count != 3) { exit 1; }", 0);
}

TEST(string_container_programs, exit_and_errors_at_any_moment) {
    expect_run(std::string(common) + "string a = make(\"a1\"); person p = make_person(\"p1\"); exit 5; string b = make(\"b1\"); person[2] q = { p, p };", "exit code 5");
    expect_run(std::string(common) + "func stop() -> string { exit 6; } string a = make(\"a1\"); person[2] q = { make_person(\"p1\"), { name = stop() } }; string b = a;", "exit code 6");
    expect_run(std::string(common) + "func main() { couple c = make_couple(\"c1\", \"c2\", \"c3\"); owned string[] l <- make_list(\"l1\", \"l2\"); exit 7; }", "exit code 7");
    expect_error("func fail() -> string { string[] n := null;\nreturn n[0]; } string a = make(\"a1\"); person p = { name = fail() }; string b = a;", null_error);
}

TEST(string_container_programs, memory_stays_the_same_in_a_loop) {
    //every pass makes and releases several texts, so what is left behind would not fit
    expect_checks("", "couple c; team t; owned string[] l := string[2]; person[2] a; for (i32 i = 0; i < 2000; i++) { couple d = make_couple(\"d1\", \"d2\", \"d3\"); c = d; d = c; c.second = d.first; t = make_team(\"t1\", \"t2\"); t.members = a; a = t.members; a[0] = c.second; l = t.names; t.names = l; l[0] = c.home; foreach (string s in l) { s += \"b\"; } foreach (person p in a) { p.name = c.home; } l := { l[1], l[0] }; c = i % 2 == 0 ? c : d; } check(c.home, \"d2\"); check(a[0].name, \"d1\");", 2, 8192);
    expect_checks("", "couple c; owned string[] l := string[2]; for (i32 i = 0; i < 2000; i++) { couple d = make_couple(\"d1\", \"d2\", \"d3\"); c = d; l = make_list(\"l1\", \"l2\"); person p = same(d.first); d.first <- p; } check(c.home, \"d2\");", 1, 4096);
}

TEST(string_container_programs, no_memory_in_the_middle_of_a_value) {
    //the first texts fit
    constexpr std::string_view big = "func grow(string s) -> string { for (i32 i = 0; i < 8; i++) { s += s; } return s; } ";

    expect_error(std::string(big) + "func main() { string s = make(\"0123456789\"); s = s + s;\ncouple c = { first = { name = s + \"a\" }, home = s + s + s + s + s + s + s + s + s + s + s + s + s + s + s + s, second = person() }; }", memory_error, {.memory_limit = 400});
    expect_error("struct item { string a; string b; constructor(string s) { a = s;\nb = s + s + s + s + s + s + s + s + s + s + s + s; } } func main() { item i = item(make(\"01234567890123456789\")); }", memory_error, {.memory_limit = 200});
    expect_error("func main() { string s = make(\"01234567890123456789\");\nowned string[] l := { s + \"a\", s + \"b\", s + \"c\", s + \"d\", s + \"e\", s + \"f\" }; }", memory_error, {.memory_limit = 250});
}

//see /docs/language/types/references.md#null: `null` for a variable that exists before its declaration
TEST(string_container_programs, null_as_the_first_value_of_a_module_variable) {
    expect_all_released(std::string(common) + "func set(string t) { if (count >= 0) { s = make(t); } } set(\"x1\"); string s = null; check(s, null); set(\"x2\"); check(s, \"x2\"); if (count != 2) { exit 1; }", 0);
    expect_all_released(std::string(common) + "bool c = true; func set(string t) { if (count >= 0) { s = make(t); } } set(\"x1\"); string s = c ? null : null; check(s, null); set(\"x2\"); check(s, \"x2\"); if (count != 2) { exit 1; }", 0);
    expect_all_released(std::string(common) + "bool c = true; func set(string t) { if (count >= 0) { s = make(t); } } set(\"x1\"); string s = !c ? null : make(\"s1\"); check(s, \"s1\"); set(\"x2\"); check(s, \"x2\"); if (count != 2) { exit 1; }", 0);
    expect_all_released(std::string(common) + "bool c = true; func set(string t) { if (c) { p := new person { name = make(t) }; l := { make(t) }; r := l; } } set(\"x1\"); owned ref person p := null; owned string[] l := null; string[] r := c ? null : null; check(p :== null); check(l :== null); check(r :== null); set(\"x2\"); check(p.name, \"x2\"); check(l[0], \"x2\"); if (count != 5) { exit 1; }", 0);
}

TEST(string_container_programs, copies_of_an_array_that_can_be_null) {
    expect_checks("bool c = true; string[2] a = c ? make_list(\"a1\", \"a2\") : null; check(a[1], \"a2\"); string[2] b = !c ? null : make_list(\"b1\", \"b2\"); check(b[0], \"b1\"); a = c ? make_list(\"a3\", \"a4\") : null; check(a[1], \"a4\"); a = !c ? null : make_list(\"a5\", \"a6\"); check(a[0], \"a5\");", 4);
    expect_checks("bool c = true; owned string[] d <- make_list(\"d1\", \"d2\"); d = c ? make_list(\"d3\", \"d4\") : null; check(d[1], \"d4\"); d = !c ? null : make_list(\"d5\", \"d6\"); check(d[0], \"d5\"); string[2] a = c ? d : null; d[0] = null; check(a[0], \"d5\"); a = !c ? null : d; check(a[0], null); check(a[1], \"d6\"); string[] r := a; d = c ? r : null; a[1] = null; check(d[1], \"d6\"); d <- c ? make_list(\"d7\", \"d8\") : null; check(d[1], \"d8\"); d <- c ? null : make_list(\"d7\", \"d8\"); check(d :== null);", 8);
    expect_checks("bool c = true; string[2] a = c ? !c ? null : make_list(\"a1\", \"a2\") : null; check(a[1], \"a2\"); a = !c ? c ? null : null : make_list(\"a3\", \"a4\"); check(a[1], \"a4\"); a = c ? make_list(\"a5\", \"a6\") : c ? null : null; check(a[1], \"a6\"); owned string[] d <- make_list(\"d1\", \"d2\"); a = c ? c ? d : null : make_list(\"a7\", \"a8\"); check(d[1], \"d2\"); check(a[1], \"d2\");", 5);
}

TEST(string_container_programs, copies_of_an_array_of_structs_that_can_be_null) {
    expect_checks("func make_persons(string a) -> owned person[] { return { make_person(a), make_person(a) }; } struct holder { string[2] names; person[2] members; } func get(bool c) -> person[2] { return c ? make_persons(\"g1\") : null; } func take(string[2] a) -> string { return a[1]; }",
                  "bool c = true; person[2] a = c ? make_persons(\"a1\") : null; check(a[1].name, \"a1\"); a = !c ? null : make_persons(\"a2\"); check(a[1].name, \"a2\"); check(get(c)[0].name, \"g1\"); check(take(c ? make_list(\"t1\", \"t2\") : null), \"t2\"); holder h = { names = c ? make_list(\"h1\", \"h2\") : null, members = !c ? null : make_persons(\"h3\") }; check(h.names[1], \"h2\"); check(h.members[1].name, \"h3\"); h.names = c ? make_list(\"h4\", \"h5\") : null; check(h.names[0], \"h4\");", 7);
}

TEST(string_container_programs, copy_of_an_array_that_is_null) {
    for (const std::string_view value : {"c ? null : make_list(\"a\", \"b\")", "!c ? make_list(\"a\", \"b\") : null", "c ? !c ? make_list(\"a\", \"b\") : null : make_list(\"a\", \"b\")", "!c ? make_list(\"a\", \"b\") : c ? null : null", "c ? null : d"}) {
        const std::string start = "func main() { bool c = true; string[2] a; owned string[] d <- make_list(\"c\", \"d\");\n";
        expect_error(start + "string[2] b = " + std::string(value) + "; }", null_error);
        expect_error(start + "a = " + std::string(value) + "; }", null_error);
        expect_error(start + "d = " + std::string(value) + "; }", null_error);
    }
}

TEST(string_container_programs, copy_to_a_module_variable_of_an_array_that_can_be_null) {
    constexpr std::string_view functions = "bool c = true; func set(string t) { if (c) { a[1] = make(t); } } set(\"x1\"); ";

    expect_all_released(std::string(common) + std::string(functions) + "string[2] a = c ? make_list(\"a1\", \"a2\") : null; check(a[1], \"a2\"); set(\"x2\"); check(a[1], \"x2\"); if (count != 2) { exit 1; }", 0);
    expect_all_released(std::string(common) + std::string(functions) + "string[2] a = !c ? null : make_list(\"a1\", \"a2\"); check(a[1], \"a2\"); set(\"x2\"); check(a[1], \"x2\"); if (count != 2) { exit 1; }", 0);
}
