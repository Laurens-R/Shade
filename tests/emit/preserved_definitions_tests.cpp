//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "../source/source_folder.hpp"
#include "emitted_source.hpp"

namespace {
    void add_name(std::string &names, const std::string_view name) {
        names += (names.empty() ? "" : ", ") + std::string(name);
    }

    /// The names of the preserved functions, in the order of the program.
    std::string get_functions(const shade::bytecode_program &program) {
        std::string names;

        for (const auto &function : program.functions) {
            if (function.is_preserved) {
                add_name(names, function.name);
            }
        }

        return names;
    }

    /// The same for the structs.
    std::string get_structs(const shade::bytecode_program &program) {
        std::string names;

        for (const auto &type : program.structs) {
            if (type.is_preserved) {
                add_name(names, type.path);
            }
        }

        return names;
    }

    /// The function `test` is preserved, and nothing else is a start of the chain.
    void expect_preserved(const std::string_view code, const std::string_view functions, const std::string_view structs) {
        SCOPED_TRACE(code);
        const emitted_source source(code);
        EXPECT_EQ(get_functions(source.program), functions);
        EXPECT_EQ(get_structs(source.program), structs);
    }

    /// The statements are the body of a preserved function `test`, which uses the struct `used` or `counted`, or the function `helper`.
    void expect_used(const std::string_view statements, const std::string_view other_functions, const std::string_view structs) {
        const auto code = std::format(R"(
struct used {{ i32 x; func unused_method() {{ }} }}
struct counted {{ i32 x; constructor(i32 a) {{ x = a; }} constructor() {{ x = 1; }} func get() -> i32 {{ return x; }} }}
struct holder {{ used inner; }}
struct other {{ i32 x; func unused_method() {{ }} }}
func helper() -> i32 {{ return 1; }}
func other_helper() -> i32 {{ return 1; }}
func make() -> used {{ return {{ x = 1 }}; }}
@external_host func exchange(const ref used u := {{ x = 5 }});
@external_host func receive() -> i32;
used variable;
used[3] variables;
@preserve func test() {{ {} }}
)", statements);
        expect_preserved(code, other_functions, structs);
    }

    /// All forms in which a type contains the struct `used`.
    constexpr auto forms = {"used", "used[2]", "used[]", "owned used[]", "ref used", "const ref used", "owned ref used", "ptr used", "ptr ptr used", "ref used[2]", "ptr used[]", "used[2][3]"};
}

//see /docs/compiler/code-generation/code-organisation.md#preserved-definitions
TEST(preserved_definitions, program_without_the_attribute) {
    expect_preserved("struct s { i32 x; func f() { } } func g() -> s { return { x = 1 }; } func main() { g().f(); }", "", "");
}

TEST(preserved_definitions, struct_in_a_field) {
    for (const std::string_view form : forms) {
        expect_preserved(std::format("struct used {{ i32 x; func f() {{ }} }} struct other {{ func f() {{ }} }} @preserve struct start {{ private {} field; }}", form), "used::f", "used, start");
    }
}

TEST(preserved_definitions, struct_in_a_parameter) {
    for (const std::string_view form : forms) {
        expect_preserved(std::format("struct used {{ i32 x; func f() {{ }} }} struct other {{ func f() {{ }} }} @preserve func test({} a) {{ }}", form), "used::f, test", "used");
    }
}

//the function never returns, so only its result has the type
TEST(preserved_definitions, struct_in_a_result) {
    for (const std::string_view form : forms) {
        expect_preserved(std::format("struct used {{ i32 x; func f() {{ }} }} struct other {{ func f() {{ }} }} @preserve func test() -> {} {{ while (true) {{ }} }}", form), "used::f, test", "used");
    }
}

//the constructor runs for a zero value, so there is no call that leaves the argument out
TEST(preserved_definitions, default_value_of_a_constructor) {
    expect_preserved("@alias(u32[2]) struct pair { u32 x; u32 y; } @preserve struct start { u32 a; constructor(u32[2] v = pair { x = 1, y = 2 }) { a = v[0]; } }", "start::constructor", "pair, start");
}

TEST(preserved_definitions, everything_of_a_struct) {
    expect_preserved(R"(
func one() -> i32 { return 1; }
func two() { }
func three() { }
func four() { }
func five() { }
@preserve
struct start {
    i32 x;
    constructor() { x = one(); }
    private constructor(i32 a) { two(); }
    func public_method() { three(); }
    private func private_method() { four(); }
    destructor() { five(); }
}
struct other { func f() { one(); } }
)", "one, two, three, four, five, start::constructor, start::constructor, start::public_method, start::private_method, start::destructor", "start");
}

TEST(preserved_definitions, struct_of_a_method_or_constructor) {
    expect_preserved("struct s { i32 x; func f() { } func g() { } } s v; @preserve func test() { v.f(); }", "s::f, s::g, test", "s");
    expect_used("counted(1);", "counted::constructor, counted::constructor, counted::get, test", "counted");
}

TEST(preserved_definitions, several_steps) {
    expect_preserved("func c() { } func b() { c(); } func a() { b(); } func unused() { a(); } @preserve func test() { a(); }", "c, b, a, test", "");
    expect_preserved("struct c { func f() { } } struct b { ref c field; } struct a { b[] field; } struct unused { a field; } @preserve struct start { owned ref a field; }", "c::f", "c, b, a, start");
    //from a function to a struct, to a function and to a struct again
    expect_preserved("struct b { i32 x; func g() { } } func f(ptr b p) { } struct a { i32 x; func h() { f(null); } } @preserve func test(a v) { }", "b::g, f, a::h, test", "b, a");
}

TEST(preserved_definitions, instances_of_a_struct) {
    constexpr std::string_view functions = "used::unused_method, test";

    for (const std::string_view statements : {
             "used u;",
             "used[2] u;",
             "owned ref used u := null;",
             "ptr used u := null;",
             "var u = used { x = 1 };",
             "used { x = 1 };",
             "used();",
             "owned ref used u := new used { x = 1 };",
             "owned used[] u := used[4];",
             "owned used[] u := { { x = 1 }, { x = 2 } };",
             "i32 x = variable.x;",
             "variable.x = 5;",
             "++variable.x;",
             "i32 x = variables[1].x;",
             "u64 x = lengthof(variables);",
             "foreach (used u in variables) { }",
             "foreach (var u in variables) { }",
             "for (used u = variable; false; u.x = 1) { }",
             "exchange();",
             "exchange(variable);",
             "if (true) { } else if (false) { } else { used u; }",
             "while (false) { { used u; } }"
         }) {
        expect_used(statements, functions, "used");
    }

    expect_used("make();", "used::unused_method, make, test", "used");
    expect_used("holder h;", functions, "used, holder");
    expect_used("counted c;", "counted::constructor, counted::constructor, counted::get, test", "counted");
}

//every place in a statement that can contain an expression
TEST(preserved_definitions, calls_everywhere_in_a_body) {
    for (const std::string_view statements : {
             "helper();",
             "i32 x = helper();",
             "i32 x; x = helper();",
             "i32 x; x += helper();",
             "i32 x = 1 + helper();",
             "i32 x = -helper();",
             "i64 x = helper();",
             "bool x = true && helper() == 1;",
             "i32 x = helper() > 0 ? 1 : 2;",
             "i32 x = true ? helper() : 2;",
             "i32 x = true ? 2 : helper();",
             "if (helper() == 1) { }",
             "if (true) { helper(); }",
             "if (true) { } else if (helper() == 1) { }",
             "if (true) { } else if (true) { helper(); }",
             "if (true) { } else { helper(); }",
             "while (helper() == 1) { }",
             "while (true) { helper(); }",
             "for (i32 i = helper(); i < 1; ++i) { }",
             "for (i32 i = 0; i < helper(); ++i) { }",
             "for (i32 i = 0; i < 1; i += helper()) { }",
             "for (i32 i = 0; i < 1; ++i) { helper(); }",
             "foreach (i32 i in { helper() }) { }",
             "foreach (i32 i in { 1 }) { helper(); }",
             "{ { helper(); } }",
             "i32[2] x; i32 y = x[helper()];",
             "i32[2] x; ++x[helper()];",
             "owned i32[] x := i32[helper()];",
             "owned i32[] x := { 1, helper() };",
             "string s = \"abc\"; string t = s[helper()];",
             "string s = \"a\" + helper();",
             "exit helper();"
         }) {
        expect_used(statements, "helper, test", "");
    }

    expect_preserved("func helper() -> i32 { return 1; } @preserve func test() -> i32 { return helper(); }", "helper, test", "");
    expect_preserved("func helper() -> i32 { return 1; } func f(i32 a, i32 b) { } @preserve func test() { f(1, helper()); }", "helper, f, test", "");
}

TEST(preserved_definitions, function_as_a_value) {
    expect_used("ref func() -> i32 f := helper;", "helper, test", "");
    //the function around an external function has code in Shade
    expect_preserved("@external_host func receive() -> i32; func other() { } @preserve func test() { ref func() -> i32 f := receive; }", "test, <value of receive>", "");
}

TEST(preserved_definitions, external_function) {
    expect_used("i32 x = receive();", "test", "");
}

TEST(preserved_definitions, lambda) {
    const emitted_source source(R"(
struct used { i32 x; func f() { } }
struct captured { i32 x; func f() { } }
struct other { i32 x; func f() { } }
func helper() { }
func inner() { }
captured variable;
func unused() { var f := () { other o; }; }
@preserve
func test() {
    captured c = variable;
    var f := [c]() { used u; helper(); var g := () { inner(); }; };
}
)");
    EXPECT_EQ(get_structs(source.program), "used, captured");
    const auto count = [&source](const bool is_preserved) {
        return std::ranges::count_if(source.program.functions, [is_preserved](const auto &function) { return function.is_preserved == is_preserved && function.signature.has_object; });
    };
    //the two in `test`, and not the one in `unused`
    EXPECT_EQ(count(true), 2);
    EXPECT_EQ(count(false), 1);

    for (const std::string_view name : {"helper", "inner", "test", "used::f", "captured::f"}) {
        EXPECT_TRUE(std::ranges::any_of(source.program.functions, [name](const auto &function) { return function.name == name && function.is_preserved; })) << name;
    }

    for (const std::string_view name : {"unused", "other::f"}) {
        EXPECT_TRUE(std::ranges::any_of(source.program.functions, [name](const auto &function) { return function.name == name && !function.is_preserved; })) << name;
    }
}

TEST(preserved_definitions, aliases) {
    constexpr std::string_view alias = "@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; func f() { } } ";
    expect_preserved(std::string(alias) + "@preserve func test() { vec4 a; }", "vec4::f, test", "");
    expect_preserved(std::string(alias) + "@preserve func test(simd128<f32> a) { a = a + vec4(1.0); }", "vec4::f, test", "");
    //the default value of a field is a part of the code that creates the struct
    expect_preserved(std::string(alias) + "@preserve struct start { i32 x; simd128<f32> field = vec4(1.0); }", "vec4::f", "");
}

TEST(preserved_definitions, circles) {
    expect_preserved("func a() { b(); } func b() { a(); } func c() { a(); } @preserve func test() { b(); test(); }", "a, b, test", "");
    expect_preserved("struct a { ref b next; ref a same; func f() { } } struct b { ref a next; func f() { } } struct c { ref a next; func f() { } } @preserve struct start { ref b field; }", "a::f, b::f", "a, b, start");
}

TEST(preserved_definitions, instances_of_generic_code) {
    //the other instances of the same struct and function are not used
    expect_preserved(R"(
struct weapon { i32 damage; func repair() { } }
struct tool { i32 size; func repair() { } }
struct box<T> { owned T[] items; func get_count() -> i32 { return 1; } func never_used(T value) { } }
func show<T>(T value) { }
func unused() { box<tool> b; b.get_count(); show<bool>(true); }
@preserve func test() { box<weapon> b; b.get_count(); show<i32>(5); }
)", "weapon::repair, test, box<weapon>::get_count, show<i32>", "weapon, box<weapon>");
    //behind a reference in a field
    expect_preserved("struct box<T> { T value; } struct used { i32 x; } @preserve struct start { ref box<used> field; }", "", "used, start, box<used>");
}

TEST(preserved_definitions, attribute_of_a_template) {
    expect_preserved("struct a { i32 x; } struct b { i32 x; } @preserve func f<T>(T value) { } func g<T>(T value) { } a v; b w; func test() { f<a>(v); f<i32>(1); g<b>(w); }", "f<a>, f<i32>", "a");
    expect_preserved("@preserve struct box<T> { T value; func f() { } func g() { } } struct other<T> { T value; } box<i32> a; other<i32> b; a.f();", "box<i32>::f", "box<i32>");
    //without an instance, there is nothing
    expect_preserved("func helper() { } @preserve func f<T>(T value) { helper(); }", "", "");
}

TEST(preserved_definitions, struct_that_is_only_in_a_function_type) {
    constexpr std::string_view other = "struct other { i32 x; func f() { } } ";
    expect_preserved(std::string(other) + "@preserve struct start { ref func(other) -> ref other field; }", "", "start");
    expect_preserved(std::string(other) + "@preserve func test(ref func(other) a) -> ref func() -> other { ref func(other) b := a; return null; }", "test", "");
}

TEST(preserved_definitions, what_uses_a_preserved_definition) {
    expect_preserved("@preserve func test() { } func user() { test(); }", "test", "");
    expect_preserved("@preserve struct start { i32 x; } struct user { start field; func f() { } } func g(start s) { }", "", "start");
}

TEST(preserved_definitions, main_function) {
    expect_preserved("struct s { i32 x; } func helper() { } func other() { } @preserve func main() { s v; helper(); }", "helper, main", "s");
}

//only the size is used, so there is no instance
TEST(preserved_definitions, size_of_a_type) {
    expect_used("u64 x = sizeof(used);", "test", "");
}

TEST(preserved_definitions, definitions_of_another_file) {
    const source_folder folder;
    folder.add("main.shade", "import \"library.shade\";\n@preserve func test() { library::helper(); }");
    folder.add("library.shade", "module library { struct used { i32 x; func f() { } } func helper() { used u; } func other() { } }");
    shade::compiler compiler;
    //the optimizer does not run in a debug build
    const auto program = compiler.compile_from_path(folder.get_text("main.shade"), {.is_debug_build = true});
    ASSERT_TRUE(program.has_value());
    EXPECT_EQ(get_structs(*program), "library::used");
    EXPECT_EQ(get_functions(*program), "library::used::f, library::helper, test");
}
