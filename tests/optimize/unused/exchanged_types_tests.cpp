//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <set>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_function_remover.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <tests/emit/emitted_source.hpp>

namespace {
    /// The structs that can be released by the host, and the function types for the host, that are left in a program.
    std::set<std::string> get_exchanged_types(const std::string_view source) {
        emitted_source emitted(source);
        shade::unused_function_remover::run(emitted.program);
        EXPECT_EQ(shade::bytecode_verifier::find_error(emitted.program).value_or(""), "");
        std::set<std::string> names;

        for (const auto &type : emitted.program.structs) {
            if (type.step_function) {
                names.insert(type.path);
                EXPECT_TRUE(emitted.program.release_object_function);
                EXPECT_TRUE(emitted.program.release_value_function);
            }

            //nothing in these programs is preserved
            EXPECT_FALSE(type.zero_value_function);
        }

        for (const auto &type : emitted.program.function_types) {
            names.insert(type.name);
            EXPECT_TRUE(emitted.program.release_object_function);
            EXPECT_TRUE(emitted.program.release_function_value_function);
            EXPECT_TRUE(emitted.program.release_host_value_function);
        }

        return names;
    }

    constexpr std::string_view file = "struct file { string name; } struct other { string name; }\n";

    /// The types of a program that calls a function of the host with this declaration, such as `(file a) -> i32`.
    void expect_types(const std::string_view declaration, const std::string_view arguments, const std::set<std::string> &types, const std::string_view structs = "") {
        SCOPED_TRACE(declaration);
        const auto source = std::string(file) + std::string(structs) + "@external_host func call" + std::string(declaration) + ";\n";
        EXPECT_EQ(get_exchanged_types(source + "call(" + std::string(arguments) + ");"), types);
        //a function that is declared but not called keeps nothing, and neither does a call without a use
        EXPECT_EQ(get_exchanged_types(source), std::set<std::string>());
        EXPECT_EQ(get_exchanged_types(source + "func unused() { call(" + std::string(arguments) + "); }"), std::set<std::string>());
    }
}

TEST(exchanged_types, parameters_and_results) {
    expect_types("(file a)", "file()", {"file"});
    expect_types("() -> file", "", {"file"});
    expect_types("(i32 a, owned ref file b) -> i32", "1, null", {"file"});
    expect_types("(i32 a) -> string", "1", {});
}

TEST(exchanged_types, any_depth) {
    expect_types("(file[] a)", "null", {"file"});
    expect_types("(ref file a)", "null", {"file"});
    expect_types("(ptr file a)", "null", {"file"});
    expect_types("() -> owned file[2][]", "", {"file"});
    expect_types("(owned (ref file)[] a)", "null", {"file"});
    expect_types("(ref func(file) -> i32 f)", "null", {"file", "func(file) -> i32"});
    expect_types("(ref func(ref func() -> file) f)", "null", {"file", "func(ref func() -> file)", "func() -> file"});
    expect_types("((ref func() -> file[])[] f)", "null", {"file", "func() -> file[]"});
}

TEST(exchanged_types, fields) {
    constexpr std::string_view structs = "struct inner { ref file a; } struct outer { i32 a; inner[2] b; }\n";
    //the outer ones need no release themselves
    expect_types("(ref outer a)", "null", {"file"}, structs);
    expect_types("(ref first a)", "null", {"first", "second", "file", "func() -> file"}, "struct first { owned ref second a; } struct second { owned ref first b; ref func() -> file c; }\n");
}

TEST(exchanged_types, constructor_that_stays) {
    constexpr std::string_view source = "struct box { i32 a; constructor(ref file f) { a = 1; } constructor(ref other o) { a = 2; } } @external_host func call(ref box b);\n";
    //the program itself uses the first constructor, so the host can use it too
    EXPECT_EQ(get_exchanged_types(std::string(file) + std::string(source) + "func main() { ref file f := null; box b = box(f); call(b); }"), (std::set<std::string>{"file"}));
    //the struct is not exchanged
    EXPECT_EQ(get_exchanged_types(std::string(file) + std::string(source) + "func main() { ref file f := null; box b = box(f); }"), (std::set<std::string>()));
}

TEST(exchanged_types, functions_that_the_host_can_find) {
    //the host can only give a `file` to `take`, because the program still has it
    EXPECT_EQ(get_exchanged_types(std::string(file) + "func take(owned ref file f) { } func give() -> owned ref other { return null; } take(null);"), (std::set<std::string>{"file"}));
    EXPECT_EQ(get_exchanged_types(std::string(file) + "private func take(owned ref func() f) { } take(null);"), (std::set<std::string>()));
}

TEST(exchanged_types, value_of_a_host_function) {
    EXPECT_EQ(get_exchanged_types(std::string(file) + "@external_host func call(file a); ref func(file) f := call;"), (std::set<std::string>{"file"}));
}

TEST(exchanged_types, function_of_c) {
    //C cannot own anything
    EXPECT_EQ(get_exchanged_types("struct file { string name; } struct part { i32 a; ref file b; }\n@external_c(library = \"shade_test_library\") ref func add(ref part p) -> i32; add(null);"), (std::set<std::string>()));
}
