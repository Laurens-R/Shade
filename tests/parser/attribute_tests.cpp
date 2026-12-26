//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/attribute_instance.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";
    constexpr std::string_view no_name = "Every argument of an attribute needs a name, as in `library = \"libc\"`.";
    constexpr std::string_view missing_library = "The attribute `external_c` needs the argument `library`.";
    constexpr std::string_view missing_body = "This function needs a body. Only a function with `@external_host` or `@external_c` has none.";
    constexpr std::string_view wrong_place = "An attribute must be directly before a declaration.";
    constexpr std::string_view external_array = "A C function cannot return an array. Use a `ptr` to the first element.";
    constexpr std::string_view external_string = "A C function cannot return a string. Use a `ptr u8`, and copy the text with `string(...)`.";

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string only_for_functions(const std::string_view position, const std::string_view name) {
        return error(position, "The attribute `" + std::string(name) + "` can only be used for a function in a module.");
    }

    std::string not_exchangeable(const std::string_view position, const std::string_view type) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be exchanged with a C function.");
    }

    /// Writes attributes such as `@external_c(library = "libm": string, name = "cos": string)`. A type that is not known is a `?`.
    std::string describe_attributes(const std::vector<shade::attribute_instance> &attributes) {
        std::string result;

        for (const auto &attribute : attributes) {
            std::string arguments;

            for (const auto &argument : attribute.arguments) {
                const std::string type = argument.type != nullptr ? argument.type->full_path.to_c_string() : "?";
                arguments += (arguments.empty() ? "" : ", ") + argument.name.to_std_string() + " = \"" + argument.value.to_std_string() + "\": " + type;
            }

            result += (result.empty() ? "@" : " @") + attribute.name.to_std_string() + "(" + arguments + ")";
        }

        return result;
    }

    /// The attributes of the external function `f` with the given arguments of `@external_c`, or all errors. The attribute is on line 2.
    std::string describe_arguments(const std::string_view arguments, const std::string_view code = "") {
        parsed_source source(shade::cstring((std::string(code) + "\n@external_c(" + std::string(arguments) + ")\nref func f();").c_str()));
        return source.context.get_errors().empty() ? describe_attributes(source.get_function("f")->attributes) : source.describe_errors();
    }

    /// The marked functions, structs, modules, fields and variables, in that order. The global module is `::`.
    std::string describe_marks(parsed_source &source) {
        auto &program_structure = source.context.get_program_structure();
        std::string marks;

        const auto add_mark = [&marks](const auto &definition, const std::string_view path) {
            if (definition.has_errors) {
                marks += (marks.empty() ? "" : " ") + std::string(path.empty() ? "::" : path);
            }
        };

        for (const auto *const function : program_structure.get_functions()) {
            add_mark(*function, function->full_path.to_c_string());
        }

        for (const auto *const type : program_structure.get_types()) {
            add_mark(*type, type->full_path.to_c_string());
        }

        add_mark(*program_structure.get_global_module(), "");

        for (const auto *const module : program_structure.get_modules()) {
            add_mark(*module, module->full_path.to_c_string());
        }

        for (const auto *const type : program_structure.get_types()) {
            for (const auto &field : type->fields) {
                add_mark(field, type->full_path.to_std_string() + "." + field.name.to_c_string());
            }
        }

        for (const auto &variable : program_structure.get_global_module()->variables) {
            add_mark(variable, variable.name.to_c_string());
        }

        return marks;
    }

    /// Expects exactly these errors and marks, see `describe_marks`.
    void expect_errors_and_marks(const std::string_view code, const std::string_view errors, const std::string_view marks) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), errors);
        EXPECT_EQ(describe_marks(source), marks);
    }
}

//see /docs/compiler/parser/attributes.md#what-is-stored
TEST(attributes, what_is_stored) {
    parsed_source source("@external_host func print(const ref string text);\n"
                         "@external_c(library = \"libc\") ref func abs(i32 value) -> i32;\n"
                         "module m { @external_c(name = \"cos\", library = \"libm\") private ref func cosine(f64 x) -> f64; @external_host() func g(); }\n"
                         "func h() { }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto expect_function = [&source](const std::string_view path, const std::string_view attributes, const std::string_view signature) {
        SCOPED_TRACE(path);
        const auto *const function = source.get_function(path);
        ASSERT_NE(function, nullptr);
        EXPECT_EQ(describe_attributes(function->attributes), attributes);
        EXPECT_EQ(describe_signature(function), signature);
        EXPECT_TRUE(function->is_external);
        EXPECT_EQ(function->ast, nullptr);
    };

    expect_function("print", "@external_host()", "(const ref string text)");
    //the name of the function is filled in, without its module
    expect_function("abs", "@external_c(library = \"libc\": string, name = \"abs\": string)", "(i32 value) -> i32");
    expect_function("m::cosine", "@external_c(name = \"cos\": string, library = \"libm\": string)", "(f64 x) -> f64");
    expect_function("m::g", "@external_host()", "()");

    EXPECT_TRUE(source.get_function("m::cosine")->is_private);
    EXPECT_FALSE(source.get_function("h")->is_external);
    EXPECT_TRUE(source.get_function("h")->attributes.empty());
}

//see /docs/language/attributes.md#attributes: the value is a constant expression
TEST(attributes, constant_values) {
    const auto with_library = [](const std::string_view library) {
        return "@external_c(library = \"" + std::string(library) + "\": string, name = \"f\": string)";
    };

    EXPECT_EQ(describe_arguments("library = \"lib\" + \"m\""), with_library("libm"));
    EXPECT_EQ(describe_arguments("library = \"lib\" + 4 * 2"), with_library("lib8"));
    EXPECT_EQ(describe_arguments("library = (\"a,b\" + (\"=\"))"), with_library("a,b="));
    EXPECT_EQ(describe_arguments("library = lib", "const string lib = \"libm\" + 5;"), with_library("libm5"));
    EXPECT_EQ(describe_arguments("library = m::lib", "module m { const string lib = \"libm\"; }"), with_library("libm"));
    EXPECT_EQ(describe_arguments("library = \"lib\" + char(109) + i32('a')"), with_library("libm97"));
    EXPECT_EQ(describe_arguments("library = \"lib\" + sizeof(box<i32>)", "struct box<T> { T x; }"), with_library("lib4"));

    //a constant can be declared anywhere in its module, and is found from the module of the function
    parsed_source source("module m { @external_c(library = lib) ref func f(); const string lib = \"libm\"; }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_attributes(source.get_function("m::f")->attributes), with_library("libm"));
}

//see /docs/language/attributes.md#errors
TEST(attributes, wrong_names) {
    expect_errors_and_marks("@missing func f() { }", error("1:2", "There is no attribute with the name `missing`."), "f");
    expect_errors_and_marks("@5 func f() { }", error("1:2", "There is no attribute with the name `5`."), "f");
    expect_errors_and_marks("@external_host @external_host func f();", error("1:17", "This declaration already has the attribute `external_host`."), "f");
    expect_errors_and_marks("@external_host @external_c func f();", error("1:17", "A function cannot have both `external_host` and `external_c`."), "f");
    expect_errors_and_marks("@external_c(library = \"libc\") @external_host ref func f();", error("1:32", "A function cannot have both `external_c` and `external_host`."), "f");

    //each error belongs to one attribute, and an unknown one does not make the others wrong
    expect_errors_and_marks("@external_host @missing func f();", error("1:17", "There is no attribute with the name `missing`."), "f");
    expect_errors_and_marks("func g() { } @missing\nfunc f() { }", error("1:15", "There is no attribute with the name `missing`."), "f");
}

//see /docs/language/attributes.md#errors: attribute does not fit the declaration
TEST(attributes, other_declarations) {
    expect_errors_and_marks("@external_c struct s { }", only_for_functions("1:2", "external_c"), "s");
    expect_errors_and_marks("@external_host private enum e { x }", only_for_functions("1:2", "external_host"), "e");
    expect_errors_and_marks("@external_host module m { }", only_for_functions("1:2", "external_host"), "m");
    expect_errors_and_marks("@external_host i32 x;", only_for_functions("1:2", "external_host"), ":: x");
    expect_errors_and_marks("i32 a; @external_host private const i32 x = 1; i32 b;", only_for_functions("1:9", "external_host"), ":: x");
    expect_errors_and_marks("struct s { i32 a; @external_host i32 x; i32 b; }", only_for_functions("1:20", "external_host"), "s s.x");
    expect_errors_and_marks("struct s { @external_host func f() { } }", only_for_functions("1:13", "external_host"), "s::f");
    expect_errors_and_marks("struct s { @external_host constructor() { } @external_host destructor() { } }", only_for_functions("1:13", "external_host") + only_for_functions("1:46", "external_host"), "s::constructor s::destructor");

    //a declaration that is not registered marks the definition around it
    expect_errors_and_marks("struct s { } @missing struct s { }", error("1:15", "There is no attribute with the name `missing`.") + error("1:30", "Struct with name already exists."), "::");

    //the type of the variable is still derived
    parsed_source source("@missing var x = 1; i32 y = x;");
    EXPECT_EQ(source.describe_errors(), error("1:2", "There is no attribute with the name `missing`."));
    EXPECT_EQ(describe_variables(source.get_module("")), "i64 x; i32 y;");
    EXPECT_EQ(describe_marks(source), ":: x");
}

//see /docs/compiler/parser/attributes.md#steps: an attribute with an error is still stored, with what is known of it
TEST(attributes, stored_with_an_error) {
    parsed_source source("enum e { a, b = 5 } const string text = \"t\";\n"
                         "@a(x = \"t\" + 1, y = -5, z = u64(5)) @b struct s { @c(x = true, y = e::b) i32 x; @d(x = null, y = 1.5) func f() { } }\n"
                         "@g(x = text) enum n { a } @h(x = 9000000000) i32 v; @external_host(x = 'b') const i32 w = 1;");
    ASSERT_EQ(source.context.get_errors().size(), 7) << source.describe_errors();

    auto &program_structure = source.context.get_program_structure();
    const auto *const type = program_structure.get_type_definition("s");
    EXPECT_EQ(describe_attributes(type->attributes), "@a(x = \"t1\": string, y = \"-5\": i64, z = \"5\": u64) @b()");
    EXPECT_EQ(describe_attributes(type->fields.front().attributes), "@c(x = \"true\": bool, y = \"5\": e)");
    EXPECT_EQ(describe_attributes(source.get_function("s::f")->attributes), "@d(x = \"\": ?, y = \"1.5\": f64)");
    EXPECT_EQ(describe_attributes(program_structure.get_type_definition("n")->attributes), "@g(x = \"t\": string)");
    EXPECT_EQ(describe_attributes(source.get_module("")->find_variable("v")->attributes), "@h(x = \"9000000000\": i64)");
    EXPECT_EQ(describe_attributes(source.get_module("")->find_variable("w")->attributes), "@external_host(x = \"b\": char)");
}

//see /docs/compiler/parser/attributes.md#steps: an instance has the attributes of its template
TEST(attributes, instances) {
    //the instance `box<i32>` already exists when the arguments are parsed, and `box<u8>` does not
    parsed_source source("struct user { box<i32> a; }\n"
                         "@a(x = 1) struct box<T> { @b(x = 2) T x; @c(x = 3) func get() -> T { return this.x; } }\n"
                         "@d(x = 4) func g<T>(T x) { }\n"
                         "func f(user u) { u.a.get(); box<u8> b; g(1); }");
    ASSERT_EQ(source.context.get_errors().size(), 4) << source.describe_errors();

    for (const std::string_view path : {"box<i32>", "box<u8>"}) {
        SCOPED_TRACE(path);
        const auto *const instance = source.context.get_program_structure().get_type_definition(path);
        ASSERT_NE(instance, nullptr);
        EXPECT_EQ(describe_attributes(instance->attributes), "@a(x = \"1\": i64)");
        EXPECT_EQ(describe_attributes(instance->fields.front().attributes), "@b(x = \"2\": i64)");
        EXPECT_EQ(describe_attributes(instance->methods.front().attributes), "@c(x = \"3\": i64)");
        EXPECT_TRUE(instance->has_errors);
        EXPECT_TRUE(instance->fields.front().has_errors);
        EXPECT_TRUE(instance->methods.front().has_errors);
    }

    ASSERT_NE(source.get_function("g<i64>"), nullptr);
    EXPECT_EQ(describe_attributes(source.get_function("g<i64>")->attributes), "@d(x = \"4\": i64)");
    EXPECT_FALSE(source.get_function("f")->has_errors);
}

//see /docs/language/attributes.md#errors: attribute in the wrong place
TEST(attributes, wrong_place) {
    expect_errors_and_marks("func f() { } @external_host", error("1:14", wrong_place), "::");
    expect_errors_and_marks("func f() { } @external_host f();", error("1:14", wrong_place), "::");
    expect_errors_and_marks("i32 a; @external_host a = 1;", error("1:8", wrong_place), "::");
    expect_errors_and_marks("@external_host if (true) { }", error("1:1", wrong_place), "::");
    expect_errors_and_marks("@external_host ; func f() { }", error("1:1", wrong_place), "::");
    expect_errors_and_marks("module m { @missing @external_host } func f() { }", error("1:12", wrong_place) + error("1:21", wrong_place), "m");
    expect_errors_and_marks("struct s { i32 x; @external_host }", error("1:19", wrong_place), "s");

    //pass 1 has already reported what comes after the attribute
    expect_errors("@external_host func f(i32 x", error("1:16", "Expected a declaration or statement. Check for a missing ';' or bracket."));
}

//see /docs/language/attributes.md#errors: the errors in the arguments
TEST(attributes, wrong_arguments) {
    for (const auto &[arguments, errors] : std::vector<std::pair<std::string_view, std::string>>{
        //without a name, it is not certain which argument is missing
        {"\"libc\"", error("2:13", no_name)},
        {"\"libm\", \"cos\"", error("2:13", no_name) + error("2:21", no_name)},
        {"libc", error("2:13", no_name)},
        {"library = \"a\", name", error("2:28", no_name)},
        {"library := \"libc\"", error("2:13", no_name)},
        {"library = \"libc\",", error("2:30", no_name)},
        {"library =", error("2:21", "Expected a value after `=`.")},
        {"library = \"a\", library = \"b\"", error("2:28", "This attribute already has the argument `library`.")},
        {"library = \"a\", path = \"b\"", error("2:28", "The attribute `external_c` has no argument with the name `path`.")},
        {"", error("2:2", missing_library)},
        {"name = \"a\"", error("2:2", missing_library)},
        {"library = 5", error("2:13", "This argument must have the type `string`, but its value has the type `i64`.")},
        {"library = 1.5", error("2:13", "This argument must have the type `string`, but its value has the type `f64`.")},
        {"library = \"a\", name = true", error("2:28", "This argument must have the type `string`, but its value has the type `bool`.")},
        {"library = \"\"", error("2:13", "The argument `library` cannot be empty or null.")},
        {"library = null", error("2:13", "The argument `library` cannot be empty or null.")},
        {"library = \"a\", name = \"\" + \"\"", error("2:28", "The argument `name` cannot be empty or null.")},
        {"library = missing", error("2:23", not_constant)},
        {"library = string(5)", error("2:23", not_constant)},
        {"library = 1 < 2", error("2:13", "This argument must have the type `string`, but its value has the type `bool`.")},
        {"library = \"a\" + 0.5", "@external_c(library = \"a0.5\": string, name = \"f\": string)"},
        {"library = \"a\" + f64(4)", error("2:29", not_constant)},
        {"library = \"a\" + 1 / 0", error("2:31", "Division by zero.")}
    }) {
        SCOPED_TRACE(arguments);
        EXPECT_EQ(describe_arguments(arguments), errors);
    }

    EXPECT_EQ(describe_arguments("library = v", "string v = \"a\";"), error("2:23", not_constant));
    EXPECT_EQ(describe_arguments("library = v", "string t = \"a\"; const string v = t;"), error("2:23", "The value of `v` is not known during compilation."));
    EXPECT_EQ(describe_arguments("library = v", "const string v = null;"), error("2:13", "The argument `library` cannot be empty or null."));
    EXPECT_EQ(describe_arguments("library = m::v", "module m { private const string v = \"a\"; }"), error("2:23", "`m::v` is private, so it can only be used inside the module `m`."));

    expect_errors_and_marks("@external_c ref func f();", error("1:2", missing_library), "f");
    expect_errors_and_marks("@external_host(a = 1) func f();", error("1:16", "The attribute `external_host` has no argument with the name `a`."), "f");

    //what is known is stored, also without a name
    parsed_source source("@external_c(\"libc\", name = missing) ref func f();");
    EXPECT_EQ(describe_attributes(source.get_function("f")->attributes), "@external_c( = \"libc\": string, name = \"\": ?)");
}

//see /docs/language/functions.md#errors
TEST(external_functions, wrong_declarations) {
    expect_errors_and_marks("func f();", error("1:6", missing_body), "f");
    expect_errors_and_marks("ref func f(i32 x) -> i32;", error("1:10", missing_body), "f");
    expect_errors_and_marks("@external_host func f() { }", error("1:21", "A function with `@external_host` cannot have a body."), "f");
    expect_errors_and_marks("@external_c(library = \"a\") func f() { }", error("1:33", "A function with `@external_c` cannot have a body."), "f");
    expect_errors_and_marks("@external_c(library = \"a\") func f();", error("1:28", "A function with `@external_c` must be declared with `ref func`."), "f");
    expect_errors_and_marks("@external_host ref func f();", error("1:16", "A function with `@external_host` must be declared with `func`, without `ref`."), "f");
    expect_errors_and_marks("@external_host func main();", error("1:21", "The function `main` in the global module cannot be an external function."), "main");
    expect_errors_and_marks("@external_host func main() { }", error("1:21", "The function `main` in the global module cannot be an external function."), "main");
    expect_errors_and_marks("module m { @external_host func main(); }", "", "");
    expect_errors_and_marks("@external_host func if();", error("1:21", "Invalid function name"), "if");

    //the body and signature of a function with a wrong attribute are still parsed
    parsed_source source("@external_host func f(ref func() x) -> i32[] { return missing; }");
    EXPECT_EQ(source.describe_errors(), error("1:21", "A function with `@external_host` cannot have a body.") + error("1:55", "Could not parse expression. Unknown token found."));
    EXPECT_EQ(describe_signature(source.get_function("f")), "(ref func() x) -> i32[]");
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(external_functions, types_of_c) {
    const std::string code = "struct point { i32 x; ref func() action; string name; } enum e { a } func f() { }\n@external_c(library = \"a\")\nref func g";
    const auto other_elements = [](const std::string_view position, const std::string_view type) {
        return error(position, "C cannot use the elements of a `" + std::string(type) + "`, because each of them consists of two parts. Use an array of `ptr`.");
    };

    for (const std::string signature : {
        "(i32 a, bool b, e c, string d, point p)", "(ptr point a, ref point b, const ref string c)", "(i32[] a, i32[4] b, i32[2][3] c, ptr u8[] d, const ptr ptr point[3] e)", "(ptr ptr u8 a)",
        "() -> i32", "() -> point", "() -> ptr point", "() -> ptr ptr u8", "() -> ref point"
    }) {
        SCOPED_TRACE(signature);
        expect_errors(code + signature + ";", "");
    }

    for (const auto &[signature, errors] : std::vector<std::pair<std::string, std::string>>{
        {"(i32 a, owned ref point p)", not_exchangeable("3:19", "owned ref point")},
        {"(ref func(i32) -> i32 a)", not_exchangeable("3:12", "ref func(i32) -> i32")},
        {"() -> owned ref point", not_exchangeable("3:17", "owned ref point")},
        {"() -> ref func()", not_exchangeable("3:17", "ref func()")},
        {"(owned i32[] a)", not_exchangeable("3:12", "owned i32[]")},
        {"() -> owned i32[]", not_exchangeable("3:17", "owned i32[]")},
        {"() -> i32[]", error("3:17", external_array)},
        {"() -> i32[4]", error("3:17", external_array)},
        {"() -> ref i32[]", error("3:17", external_array)},
        {"() -> ptr i32[]", error("3:17", external_array)},
        {"() -> string", error("3:17", external_string)},
        {"() -> const string", error("3:17", external_string)},
        {"() -> ref string", error("3:17", external_string)},
        {"(string[] a)", other_elements("3:12", "string[]")},
        {"(string[2] a)", other_elements("3:12", "string[2]")},
        {"(ref point[] a)", other_elements("3:12", "ref point[]")},
        {"(i32[][] a)", other_elements("3:12", "i32[][]")},
        {"(i32[3][] a)", other_elements("3:12", "i32[3][]")},
        {"(ref func()[] a)", other_elements("3:12", "ref func()[]")}
    }) {
        SCOPED_TRACE(signature);
        expect_errors_and_marks(code + signature + ";", errors, "g");
    }

    //the rules only hold for a function with one of the attributes
    expect_errors("func g() -> i32[];", error("1:6", missing_body));
}

//the examples of /docs/language/functions.md#exchanging-values-with-c and #exchanging-values-with-the-host
TEST(external_functions, examples) {
    expect_errors(R"(
        @external_c(library = "libc") ref func getenv(string name) -> ptr u8;
        string home = string(getenv("HOME"));
    )", "");
    expect_errors(R"(
        struct sqlite3 { }
        @external_c(library = "sqlite3") ref func sqlite3_open(string path, ptr ptr sqlite3 result) -> i32;
        @external_c(library = "sqlite3") ref func sqlite3_exec(ptr sqlite3 db, string sql, ptr ptr u8 message) -> i32;
        @external_c(library = "sqlite3") ref func sqlite3_free(ptr u8 text);
        string sql = "";
        ptr sqlite3 db;
        sqlite3_open("a.db", db);
        ptr u8 raw;
        sqlite3_exec(db, sql, raw);
        string message = string(raw);
        sqlite3_free(raw);
    )", "");
    expect_errors(R"(
        @external_c(library = "libc") ref func execv(string path, const ptr u8[] arguments) -> i32;
        string option = "-l";
        const ptr u8[3] arguments = {ptr("ls"), ptr(option), null};
        execv("/bin/ls", arguments);
    )", "");
    expect_errors(R"(
        @external_host func read_line() -> string;
        @external_host func read_lines(const ref string path) -> owned string[];
        @external_host func on_click(owned ref func(i32, i32) handler);
        @external_host func print(const ref string text);
        string line = read_line();
        owned string[] lines <- read_lines("a.txt");
        on_click((i32 x, i32 y) { print(line); });
    )", "");
}

//see /docs/language/functions.md#exchanging-values-with-the-host
TEST(external_functions, types_of_the_host) {
    for (const std::string signature : {
        "(i32 a, string b, point c, ref point d, owned ref point e)", "(string[] a, ref point[] b, i32[][] c, owned string[] d, i32[4] e)", "(ref func(i32) -> i32 a, owned ref func() b, ptr ptr u8 c)",
        "() -> string", "() -> ref string", "() -> i32[]", "() -> owned string[]", "() -> i32[4]", "() -> owned ref point", "() -> ref func()", "() -> owned ref func(i32) -> string"
    }) {
        SCOPED_TRACE(signature);
        expect_errors("struct point { } @external_host func g" + signature + ";", "");
    }
}

//see /docs/language/functions.md#external-functions: it is called like any other function
TEST(external_functions, calls) {
    parsed_source source("module m { @external_host func print(string text, i32 count = 1 + 1); @external_host func print(bool value); func print(point p) { } struct point { } }\n"
                         "@external_c(library = \"libc\") ref func abs(i32 value) -> i32;\n"
                         "func f() { m::print(\"a\"); m::print(true); i32 a = abs(-5); ref func(i32) -> i32 g := abs; g(1); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")),
              "print[\"a\"] print[true] (define a (= a abs[(- 5)])) (define g (:= g abs)) (call g 1)");

    const auto print_functions = source.context.get_program_structure().get_function_definitions("m::print");
    ASSERT_EQ(print_functions.size(), 3);
    EXPECT_EQ(source.get_function("f")->ast->at(1).related_function_definition, print_functions[1]);

    expect_errors("module m { @external_host private func g(); func h() { g(); } }\nfunc f() { m::g(); }", error("2:12", "`m::g` is private, so it can only be used inside the module `m`."));
    expect_errors("@external_host func g(i32 a); func g(i32 b) { }", error("1:36", "A function with this name and the same parameter types already exists."));
    expect_errors("struct g { } @external_host func g();", error("1:34", "This name is already used for a struct."));
    expect_errors("i32 g; @external_host func g();", error("1:28", "Function name conflicts with variable in parent scope."));
}

//see /docs/compiler/parser/attributes.md#external-functions
TEST(external_functions, calls_give_no_further_errors) {
    const std::string call = "\nfunc f() { i32 a = g(1); }";

    for (const std::string_view declaration : {
        "func g(i32 x) -> i32;", "@missing func g(i32 x) -> i32 { return x; }", "@external_c ref func g(i32 x) -> i32;", "@external_host ref func g(i32 x) -> i32;",
        "@external_c(library = \"a\") ref func g(ref func() x) -> i32;", "@external_c(library = \"a\") ref func g(i32 x) -> i32[];", "@external_host func g(owned ref i32 x) -> i32 { return 1; }"
    }) {
        SCOPED_TRACE(declaration);
        parsed_source source(shade::cstring((std::string(declaration) + call).c_str()));
        get_only_error_message(source);
        EXPECT_EQ(describe_marks(source), "g");
    }
}

//see /docs/language/functions.md#libraries-for-each-platform
TEST(attributes, platforms) {
    parsed_source source("@external_c(library = \"libc\", platform = \"macos\")\n@external_c(library = \"ucrtbase\", name = \"_abs\", platform = \"win\" + \"dows\")\n@external_c(library = \"c\")\nref func abs(i32 value) -> i32;");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_attributes(source.get_function("abs")->attributes),
              "@external_c(library = \"libc\": string, platform = \"macos\": string, name = \"abs\": string) "
              "@external_c(library = \"ucrtbase\": string, name = \"_abs\": string, platform = \"windows\": string) "
              "@external_c(library = \"c\": string, name = \"abs\": string)");

    //only one platform, and constants that are declared later
    expect_errors("@external_c(platform = p, library = \"a\") ref func f(); const string p = \"windows\";", "");
}

//see /docs/language/attributes.md#errors
TEST(attributes, wrong_platforms) {
    const std::string unknown = "The platforms are: `macos`, `windows`.";

    EXPECT_EQ(describe_arguments("library = \"a\", platform = \"linux\""), error("2:28", "There is no platform with the name `linux`. " + unknown));
    EXPECT_EQ(describe_arguments("library = \"a\", platform = \"MacOS\""), error("2:28", "There is no platform with the name `MacOS`. " + unknown));
    EXPECT_EQ(describe_arguments("library = \"a\", platform = \"\""), error("2:28", "The argument `platform` cannot be empty or null."));
    EXPECT_EQ(describe_arguments("library = \"a\", platform = null"), error("2:28", "The argument `platform` cannot be empty or null."));
    EXPECT_EQ(describe_arguments("library = \"a\", platform = 5"), error("2:28", "This argument must have the type `string`, but its value has the type `i64`."));
    EXPECT_EQ(describe_arguments("platform = \"macos\""), error("2:2", missing_library));
    expect_errors_and_marks("@external_host(platform = \"macos\") func f();", error("1:16", "The attribute `external_host` has no argument with the name `platform`."), "f");
}

//see /docs/language/attributes.md#errors: attribute is given twice
TEST(attributes, repeated_platforms) {
    const std::string for_macos = "@external_c(library = \"a\", platform = \"macos\")\n";
    const std::string for_all = "@external_c(library = \"a\")\n";
    const std::string function = "ref func f();";
    const std::string_view twice_for_macos = "This declaration already has the attribute `external_c` for the platform `macos`.";
    const std::string_view twice_for_all = "This declaration already has the attribute `external_c` without a platform.";

    expect_errors_and_marks(for_macos + for_macos + function, error("2:2", twice_for_macos), "f");
    expect_errors_and_marks(for_all + for_all + function, error("2:2", twice_for_all), "f");
    expect_errors_and_marks(for_macos + for_all + for_macos + for_all + function, error("3:2", twice_for_macos) + error("4:2", twice_for_all), "f");

    //it is not certain for which platform an attribute with an error is
    const std::string for_unknown = "@external_c(library = \"a\", platform = \"x\")\n";
    const std::string unknown_platform = "There is no platform with the name `x`. The platforms are: `macos`, `windows`.";
    expect_errors_and_marks(for_all + for_unknown + for_unknown + function, error("2:28", unknown_platform) + error("3:28", unknown_platform), "f");
    expect_errors_and_marks(for_all + "@external_c(\"a\") " + function, error("2:13", no_name), "f");

    //the other rules hold for each of them
    expect_errors_and_marks("@external_c(library = \"a\") @external_host\n@external_c(library = \"a\", platform = \"macos\") " + function,
                            error("1:29", "A function cannot have both `external_c` and `external_host`.") + error("2:2", "A function cannot have both `external_host` and `external_c`."), "f");
    expect_errors_and_marks(for_macos + "@external_c struct s { }", only_for_functions("1:2", "external_c") + only_for_functions("2:2", "external_c"), "s");
}

namespace {
    constexpr std::string_view wrong_variable_arguments = "`...` can only be used for a function with `@external_c`, as the last parameter and after at least one other.";
    constexpr std::string_view too_many_c_values = "A C function can have at most 32 parameters, and a call to it at most as many arguments. A struct counts as 4 of them, also as a result.";

    /// The declaration of `call` on the first line, and the function `f` with this body on the second one. The body starts at column 17.
    std::string with_variable_arguments(const std::string_view body) {
        return "struct point { i32 x; } struct file { i32 x; destructor() { } } enum u8 small { a } enum u16 color { red } enum i64 large { b } func none() { } func make() -> owned ref point { return new point { x = 1 }; } "
               "@external_c(library = \"libc\") ref func call(string format, ...) -> i32;\n"
               "func f() { /**/ " + std::string(body) + " }";
    }

    std::string repeat(const std::string_view text, const size_t count) {
        std::string result;

        for (size_t index = 0; index < count; ++index) {
            result += (index == 0 ? "" : ", ") + std::string(text) + (text.ends_with(' ') ? "x" + std::to_string(index) : "");
        }

        return result;
    }
}

//see /docs/compiler/parser/attributes.md#external-functions
TEST(variable_arguments, declarations) {
    parsed_source source("@external_c(library = \"a\", platform = \"macos\") @external_c(library = \"b\", platform = \"windows\") ref func f(string format, i32 count = 1, ...) -> i32;\n@external_c(library = \"a\") ref func g(i32 x);");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.get_function("f")->has_variable_arguments);
    EXPECT_FALSE(source.get_function("g")->has_variable_arguments);
    EXPECT_EQ(describe_signature(source.get_function("f")), "(string format, i32 count = 1) -> i32");
}

//see /docs/language/functions.md#errors: wrong place of `...`
TEST(variable_arguments, wrong_place) {
    const std::string attribute = "@external_c(library = \"a\")\n";

    expect_errors_and_marks(attribute + "ref func f(...);", error("2:12", wrong_variable_arguments), "f");
    expect_errors_and_marks(attribute + "ref func f(..., i32 a);", error("2:12", wrong_variable_arguments), "f");
    expect_errors_and_marks(attribute + "ref func f(i32 a, ..., i32 b);", error("2:19", wrong_variable_arguments), "f");
    expect_errors_and_marks(attribute + "ref func f(i32 a, ..., ...);", error("2:19", wrong_variable_arguments), "f");
    expect_errors_and_marks(attribute + "ref func f(i32 a ...);", error("2:18", wrong_variable_arguments), "f");
    expect_errors_and_marks("@external_host func f(i32 a, ...);", error("1:30", wrong_variable_arguments), "f");
    expect_errors_and_marks("func f(i32 a, ...) { }", error("1:15", wrong_variable_arguments), "f");
    expect_errors_and_marks("struct s { func f(i32 a, ...) { } }", error("1:26", wrong_variable_arguments), "s::f");
    expect_errors_and_marks("func f() { var g := (i32 a, ...) { }; }", error("1:29", wrong_variable_arguments), "f <lambda 1:21 of f>");

    //the attribute is there, so only the body is wrong
    expect_errors_and_marks(attribute + "func f(i32 a, ...) { }", error("2:6", "A function with `@external_c` cannot have a body."), "f");
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(external_functions, structs_that_cannot_be_copied) {
    const std::string code = "@external_c(library = \"a\")\nref func g";
    //the structs come after the function, so their fields are parsed in another order than they are used
    const std::string structs = ";\nstruct whole { i32 x; part[2] p; } struct part { owned ref point o; } struct point { i32 x; } struct file { destructor() { } }"
                                "struct box<T> { T value; } struct closed<T> { T value; destructor() { } } struct outer<T> { box<closed<T>> inner; }";

    for (const std::string signature : {
        "(ref file a, ptr file b, file[2] c, ref whole d, box<i32> e, box<ref file> f)", "() -> ref file", "() -> ptr whole", "() -> box<point>", "(ref closed<i32> a, box<ptr closed<i32>> b)"
    }) {
        SCOPED_TRACE(signature);
        expect_errors(code + signature + structs, "");
    }

    for (const auto &[signature, errors] : std::vector<std::pair<std::string, std::string>>{
        {"(i32 a, file b)", not_exchangeable("2:19", "file")},
        {"() -> file", not_exchangeable("2:17", "file")},
        {"(whole a)", not_exchangeable("2:12", "whole")},
        {"() -> whole", not_exchangeable("2:17", "whole")},
        {"(box<part> a)", not_exchangeable("2:12", "box<part>")},
        //the instance does not have its destructor yet
        {"(closed<i32> a)", not_exchangeable("2:12", "closed<i32>")},
        {"() -> box<closed<i32>>", not_exchangeable("2:17", "box<closed<i32>>")},
        {"(outer<i32> a)", not_exchangeable("2:12", "outer<i32>")}
    }) {
        SCOPED_TRACE(signature);
        expect_errors(code + signature + structs, errors);
    }

    const std::string call = "(i32 a, ...)" + structs + " func make() -> file { file f; return f; }\nfunc f(file a, ref file b, owned ref file c, box<closed<i32>> d, file[2] e) { ";
    expect_errors(code + call + "g(1, ptr(e), e); }", "");

    for (const auto &[argument, type] : std::vector<std::pair<std::string, std::string>>{{"a", "file"}, {"<- a", "file"}, {"b", "file"}, {"c", "file"}, {"d", "box<closed<i32>>"}, {"make()", "file"}}) {
        SCOPED_TRACE(argument);
        expect_errors(code + call + "\ng(1, " + argument + "); }", not_exchangeable("5:6", type));
    }
}

//see /docs/compiler/type-checker.md#types-of-external-functions
TEST(variable_arguments, conversions) {
    for (const auto &[statements, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"call(\"a\");", "call[\"a\"]"},
        {"call(\"a\", 5, 1.5, 'c', \"b\", true);", "call[\"a\" 5 1.5 99 \"b\" i32(true)]"},
        {"i8 a; i16 b; i32 c; i64 d; call(\"\", a, b, c, d);", "(define a) (define b) (define c) (define d) call[\"\" i32(a) i32(b) c d]"},
        {"u8 a; u16 b; u32 c; u64 d; call(\"\", a, b, c, d);", "(define a) (define b) (define c) (define d) call[\"\" i32(a) i32(b) c d]"},
        {"f32 a; f64 b; bool c; call(\"\", a, b, c, a + a, u8(5));", "(define a) (define b) (define c) call[\"\" f64(a) b i32(c) f64((+ a a)) i32(u8(5))]"},
        {"u8 a; ref u8 r := a; ref i32 s := null; call(\"\", r, s);", "(define a) (define r (:= r a)) (define s (:= s null)) call[\"\" i32(r) s]"},
        {"call(\"\", small::a, color::red, large::b);", "call[\"\" i32(small::a) i32(color::red) large::b]"},
        {"u8 a; call(\"\", <- a);", "(define a) call[\"\" i32((<- a))]"},
        {"i32 a; ptr i32 p := a; ptr ptr i32 q := p; call(\"\", p, q, null);", "(define a) (define p (:= p a)) (define q (:= q p)) call[\"\" p q null]"},
        {"string s; const string t = \"t\"; i32[4] a; i32[] b := a; call(\"\", s, t, a, b, ptr(s), ptr(a));", "(define s) (define t (= t \"t\")) (define a) (define b (:= b a)) call[\"\" s t a b const ptr(s) ptr(a)]"},
        {"point p; const point q = point { x = 1 }; ref point r := p; call(\"\", p, q, r, r.x);", "(define p) (define q (= q point{(= x 1)})) (define r (:= r p)) call[\"\" p q r r.x]"},
        //an owned variable is only lent
        {"owned ref point a := new point(); owned i32[] b := i32[4]; call(\"\", a, b);", "(define a (:= a (new point()))) (define b (:= b (new owned i32[] 4))) call[\"\" a b]"},
        {"owned ref u8 a := null; owned ref u8 b := null; bool c; call(\"\", a, c ? a : b);", "(define a (:= a null)) (define b (:= b null)) (define c) call[\"\" i32(a) i32((? c a b))]"},
        //a number is a raw address
        {"i64 a; call(\"\", ptr(a));", "(define a) call[\"\" ptr(a)]"},
        {"bool c; call(\"\", c ? 1 : 2, c ? null : null, c ? \"a\" : null);", "(define c) call[\"\" (? c 1 2) (? c null null) (? c \"a\" null)]"}
    }) {
        SCOPED_TRACE(statements);
        parsed_source source(shade::cstring(with_variable_arguments(statements).c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    parsed_source source(shade::cstring(with_variable_arguments("call(\"\", 5, 1.5, 'c');").c_str()));
    const auto &call = source.get_function("f")->ast->at(0);
    EXPECT_EQ(describe_type_of(call.get_argument_node(1)), "i64");
    EXPECT_EQ(describe_type_of(call.get_argument_node(2)), "f64");
    EXPECT_EQ(describe_type_of(call.get_argument_node(3)), "i64");
}

//see /docs/language/functions.md#errors
TEST(variable_arguments, wrong_arguments) {
    const auto other_elements = [](const std::string_view position, const std::string_view type) {
        return error(position, "C cannot use the elements of a `" + std::string(type) + "`, because each of them consists of two parts. Use an array of `ptr`.");
    };

    for (const auto &[statements, errors] : std::vector<std::pair<std::string_view, std::string>>{
        {"call(\"\", { x = 1 });", error("2:26", "The struct of this list is not known here. Write its name before the `{`.")},
        {"call(\"\", { 1, 2 });", error("2:26", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"call(\"\", none());", error("2:26", "This function does not return a value, so its result cannot be used.")},
        {"call(\"\", 9999999999999999999);", error("2:26", "This number does not fit in the type `i64`.")},
        {"call(\"\", none);", not_exchangeable("2:26", "ref func()")},
        {"call(\"\", make());", not_exchangeable("2:26", "owned ref point")},
        {"call(\"\", new point());", not_exchangeable("2:26", "owned ref point")},
        {"owned ref point a := new point(); call(\"\", <- a);", not_exchangeable("2:60", "owned ref point")},
        {"owned i32[] a := i32[4]; call(\"\", <- a);", not_exchangeable("2:51", "owned i32[]")},
        {"owned ref point a := null; bool c; call(\"\", c ? a : make());", not_exchangeable("2:63", "owned ref point")},
        {"owned ref func() a := null; call(\"\", a);", not_exchangeable("2:54", "owned ref func()")},
        {"call(\"\", i32[4]);", not_exchangeable("2:26", "owned i32[]")},
        {"string[2] a; call(\"\", a);", other_elements("2:39", "string[2]")},
        {"i32[2][] a; call(\"\", 1, a, 2);", other_elements("2:41", "i32[2][]")},
        {"const u8 a = 1; call(\"\", <- a);", error("2:45", "This is `const`, or a part of something that is, so it cannot be moved.")},
        {"call(\"\", { x = 1 }, none);", error("2:26", "The struct of this list is not known here. Write its name before the `{`.") + not_exchangeable("2:37", "ref func()")}
    }) {
        SCOPED_TRACE(statements);
        expect_errors_and_marks(with_variable_arguments(statements), errors, "f");
    }

    expect_errors(with_variable_arguments("call(\"\", () { });"), not_exchangeable("2:26", "ref func()"));
}

//see /docs/language/functions.md#errors: function with `...` as a value
TEST(variable_arguments, function_values) {
    const std::string message = "`call` has variable arguments, so it can only be called, and not be used as a value.";
    expect_errors_and_marks(with_variable_arguments("var g := call;"), error("2:26", message), "f");
    expect_errors_and_marks(with_variable_arguments("ref func(string) -> i32 g := call;"), error("2:46", message), "f");
}

//see /docs/language/functions.md#errors: too many values for C
TEST(variable_arguments, too_many_values) {
    const std::string declaration = "@external_c(library = \"a\") ref func f(";

    expect_errors(declaration + repeat("i32 ", 32) + ", ...);", "");
    expect_errors(declaration + "\n" + repeat("i32 ", 32) + ",\ni32 y, i32 z);", error("3:1", too_many_c_values));
    expect_errors(declaration + "\n" + repeat("i32 ", 32) + ",\ni32 y, ...);", error("3:1", too_many_c_values));
    expect_errors("@external_host func f(" + repeat("i32 ", 40) + ");", "");

    expect_errors(declaration + "i32 a, ...);\nfunc g() { f(" + repeat("1", 32) + "); }", "");
    expect_errors(declaration + "i32 a, ...);\nfunc g() { f(" + repeat("1", 32) + ",\n1, 2); }", error("3:1", too_many_c_values));

    //a struct can take 4 registers
    const std::string point = "struct point { i32 x; }\n";
    const std::string external = "@external_c(library = \"a\") ref func f(";
    expect_errors(point + external + repeat("point ", 8) + ");", "");
    expect_errors(point + external + repeat("point ", 7) + ", i32 a, ref point b, ptr point c, point[2] d) -> ref point;", "");
    expect_errors(point + external + repeat("point ", 7) + ", i32 a,\npoint b);", error("3:1", too_many_c_values));
    expect_errors(point + external + repeat("point ", 7) + ",\npoint b) -> point;", error("3:1", too_many_c_values));
    expect_errors(point + external + "i32 a, ...) -> point;\nfunc g(point p) { f(" + repeat("1", 28) + ",\np, 1); }", error("4:1", too_many_c_values));
    expect_errors(point + external + "i32 a, ...) -> point;\nfunc g(point p) { f(" + repeat("1", 24) + ", p); }", "");
}

//see /docs/compiler/type-checker.md#generic-code
TEST(variable_arguments, generic_code) {
    const std::string code = "struct point { i32 x; } @external_c(library = \"a\") ref func call(string format, ...);\nfunc g<T>(T x, ref T r) { call(\"\", x, r, u8(1)); }\n";

    parsed_source source(shade::cstring((code + "func f(u8 a, f32 b, string s, point p) { g(a, a); g(b, b); g(s, s); g(p, p); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("g")), "call[\"\" x r i32(u8(1))]");
    EXPECT_EQ(describe_function(source.get_function("g<u8>")), "call[\"\" i32(x) i32(r) i32(u8(1))]");
    EXPECT_EQ(describe_function(source.get_function("g<f32>")), "call[\"\" f64(x) f64(r) i32(u8(1))]");
    EXPECT_EQ(describe_function(source.get_function("g<string>")), "call[\"\" x r i32(u8(1))]");
    EXPECT_EQ(describe_function(source.get_function("g<point>")), "call[\"\" x r i32(u8(1))]");
}

//see /docs/compiler/parser/attributes.md#external-functions
TEST(variable_arguments, calls_give_no_further_errors) {
    parsed_source source("@external_c(library = \"a\") ref func g(..., i32 x);\nfunc f() { g({ 1 }, 2, 3); var h := g; }");
    EXPECT_EQ(source.describe_errors(), error("1:39", wrong_variable_arguments));
    EXPECT_EQ(describe_marks(source), "g");
}
