//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_function_remover.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/callable_function.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/struct_description.hpp>
#include <shared/bytecode/test_description.hpp>
#include <tests/emit/emitted_source.hpp>

using shade::bytecode_program;
using shade::function_number;

namespace {
    /// Functions with the names "0", "1" and so on, which only return.
    bytecode_program create_program(const size_t count) {
        bytecode_program program = {.files = {"main.shade"}};

        for (size_t index = 0; index < count; ++index) {
            const auto function = shade::function_builder::add_function(program, std::to_string(index), {});
            shade::function_builder(program, function).block_ends.return_values();
        }

        return program;
    }

    /// The names of all functions that are left of a program in Shade.
    std::set<std::string> get_remaining_names(const std::string_view source) {
        emitted_source emitted(source);
        shade::unused_function_remover::run(emitted.program);
        EXPECT_EQ(shade::bytecode_verifier::find_error(emitted.program).value_or(""), "");
        const auto names = std::views::transform(emitted.program.functions, &shade::bytecode_function::name);

        return {names.begin(), names.end()};
    }

    std::vector<std::string> get_names(const bytecode_program &program) {
        std::vector<std::string> names;

        for (const auto &function : program.functions) {
            names.push_back(function.name);
        }

        return names;
    }
}

TEST(unused_function_remover, tests) {
    auto program = create_program(3);
    program.is_test_build = true;
    program.tests = {{.path = "2", .function = function_number{2}}, {.path = "1", .function = function_number{1}}};
    shade::unused_function_remover::run(program);

    EXPECT_EQ(get_names(program), (std::vector<std::string>{"1", "2"}));
    EXPECT_EQ(program.tests, (std::vector<shade::test_description>{{.path = "2", .function = function_number{1}}, {.path = "1", .function = function_number{0}}}));
}

TEST(unused_function_remover, functions_of_instructions) {
    auto program = create_program(2);
    program.functions.push_back({.name = "start"});
    program.functions.push_back({.name = "3"});
    program.functions.push_back({.name = "4"});
    program.functions.push_back({.name = "5"});
    program.start_function = function_number{2};

    shade::function_builder start(program, function_number{2});
    start.set_position({.line = 1});
    start.calls.call(function_number{4}, {});
    start.block_ends.return_values();
    //3 and 5 only have uses in each other
    shade::function_builder third(program, function_number{3});
    third.constants.function_address(function_number{5});
    third.block_ends.return_values();
    shade::function_builder fourth(program, function_number{4});
    fourth.constants.function_address(function_number{1});
    fourth.block_ends.return_values();
    shade::function_builder fifth(program, function_number{5});
    fifth.constants.function_address(function_number{3});
    fifth.block_ends.return_values();

    shade::unused_function_remover::run(program);

    EXPECT_EQ(get_names(program), (std::vector<std::string>{"1", "start", "4"}));
    EXPECT_EQ(program.start_function, function_number{1});
    EXPECT_EQ(program.functions[1].blocks[0].instructions[0].reference, 2);
    EXPECT_EQ(program.functions[2].blocks[0].instructions[0].reference, 0);
}

TEST(unused_function_remover, functions_of_the_lists) {
    //each odd number has a use
    auto program = create_program(16);
    program.start_function = function_number{1};
    program.end_function = function_number{3};
    program.release_object_function = function_number{5};
    program.release_value_function = function_number{6};
    program.release_function_value_function = function_number{8};
    program.release_host_value_function = function_number{10};
    program.callable_functions = {{.declaration = {.path = "a"}, .function = function_number{0}}, {.declaration = {.path = "b"}, .function = function_number{7}}, {.declaration = {.path = "c"}, .function = function_number{2}}};
    program.function_types = {{.name = "func()", .function = function_number{4}}};
    program.structs = {{.path = "box", .step_function = function_number{9}, .step_count = 1, .constructors = {{.parameter_types = {"i32"}, .function = function_number{12}}, {.function = function_number{11}}}, .has_zero_value = true, .zero_value_function = function_number{14}}};

    program.functions[1].blocks.clear();
    shade::function_builder code(program, function_number{1});
    code.set_position({.line = 1});

    for (const uint32_t number : {5, 7, 9, 11, 13, 15}) {
        code.calls.call(function_number{number}, {});
    }

    code.block_ends.return_values();

    shade::unused_function_remover::run(program);

    EXPECT_EQ(get_names(program), (std::vector<std::string>{"1", "3", "5", "7", "9", "11", "13", "15"}));
    EXPECT_EQ(program.start_function, function_number{0});
    EXPECT_EQ(program.end_function, function_number{1});
    EXPECT_EQ(program.release_object_function, function_number{2});
    EXPECT_EQ(program.release_value_function, std::nullopt);
    EXPECT_EQ(program.release_function_value_function, std::nullopt);
    EXPECT_EQ(program.release_host_value_function, std::nullopt);
    EXPECT_EQ(program.callable_functions, (std::vector<shade::callable_function>{{.declaration = {.path = "b"}, .function = function_number{3}}}));
    EXPECT_TRUE(program.function_types.empty());
    //the struct is not exchanged. What it has stays, and only the numbers are gone, also those of functions that stay.
    EXPECT_EQ(program.structs, (std::vector<shade::struct_description>{{.path = "box", .step_count = 1, .constructors = {{.parameter_types = {"i32"}}, {}}, .has_zero_value = true}}));
}

TEST(unused_function_remover, description_of_a_struct) {
    //every function has a use, so none is removed
    auto program = create_program(4);
    program.start_function = function_number{0};
    program.release_object_function = function_number{1};
    program.release_value_function = function_number{1};
    program.external_functions = {{.declaration = {.path = "give", .parameter_types = {"ref exchanged"}}}};
    const shade::struct_description description = {.step_function = function_number{1}, .step_count = 1, .constructors = {{.function = function_number{2}}}, .has_zero_value = true, .zero_value_function = function_number{3}};

    for (const std::string path : {"exchanged", "other"}) {
        program.structs.push_back(description);
        program.structs.back().path = path;
    }

    program.functions[0].blocks.clear();
    shade::function_builder code(program, function_number{0});
    code.set_position({.line = 1});

    for (const uint32_t number : {1, 2, 3}) {
        code.calls.call(function_number{number}, {});
    }

    code.calls.call_external(shade::external_function_number{0}, {});
    code.block_ends.return_values();
    auto expected = program;
    expected.structs[1] = {.path = "other", .step_count = 1, .constructors = {{}}, .has_zero_value = true};

    //the second time finds the same
    for (const int run : {1, 2}) {
        SCOPED_TRACE(run);
        shade::unused_function_remover::run(program);
        EXPECT_EQ(program, expected);
    }
}

TEST(unused_function_remover, functions_that_count_texts) {
    auto program = create_program(3);
    program.start_function = function_number{0};
    program.share_text_function = function_number{1};
    program.release_text_function = function_number{2};
    auto &instructions = program.functions[0].blocks[0].instructions;
    instructions.insert(instructions.begin(), {.reference = 2, .operation = shade::opcode::call});

    shade::unused_function_remover::run(program);

    EXPECT_EQ(get_names(program), (std::vector<std::string>{"0", "2"}));
    EXPECT_EQ(program.share_text_function, std::nullopt);
    EXPECT_EQ(program.release_text_function, function_number{1});
}

TEST(unused_function_remover, functions_without_a_use) {
    //the start function has no name
    EXPECT_EQ(get_remaining_names(R"(
func unused() { }
func first() { second(); }
func second() { first(); }
func only_used_by_an_unused_one() -> i32 { return 1; }
func other() -> i32 { return only_used_by_an_unused_one(); }
func calls_itself(i32 n) { if (n > 0) { calls_itself(n - 1); } }
struct point { i32 x; constructor() { } constructor(i32 a) { x = a; } func get() -> i32 { return x; } destructor() { } }
struct pair { i32 a; string b; }
module m { func a() { } private func b(ref func(pair) -> i32 f) { } }
)"), (std::set<std::string>{""}));
}

TEST(unused_function_remover, functions_that_stay) {
    //as a value
    EXPECT_EQ(get_remaining_names("func a() -> i32 { return 1; } func b() { } ref func() -> i32 f := a;"), (std::set<std::string>{"", "a"}));
    //the destructor of an object that is released
    EXPECT_EQ(get_remaining_names("struct file { i32 id; destructor() { id = 0; } func get() -> i32 { return id; } } func main() { owned ref file f := new file(); }"), (std::set<std::string>{"", "main", "file::destructor", "release an object", "release step of file"}));
    //a lambda
    const auto names = get_remaining_names("func a() { } func b() { } func main() { var f := []() { a(); }; f(); }");
    EXPECT_EQ(names.size(), 4);
    EXPECT_TRUE(names.contains("a"));
    EXPECT_FALSE(names.contains("b"));
}

TEST(unused_function_remover, preserved_functions) {
    EXPECT_EQ(get_remaining_names(R"(
@preserve func a() { b(); }
func b() { ref func() f := c; }
func c() { }
@preserve private func d() { }
@preserve func e<T>(T value) -> T { return value; }
func unused() { e<i32>(1); }
@preserve @macro func f() { }
)"), (std::set<std::string>{"", "a", "b", "c", "d", "e<i32>", "f"}));
}

TEST(unused_function_remover, preserved_struct) {
    constexpr std::string_view source = R"(
struct other { string text; constructor() { } constructor(string t) { text = t; } func read() -> string { return text; } destructor() { } }
struct box {
    ref func(other) -> i32 run;
    constructor() { }
    constructor(i32 a) { }
    private func get() -> i32 { return 1; }
    destructor() { }
}
)";

    //the host can give an `other` to `run`, and get a function value with that type
    EXPECT_EQ(get_remaining_names(std::string("@preserve") + std::string(source.substr(source.find("struct box"))).insert(0, " ") + std::string(source.substr(0, source.find("struct box")))), (std::set<std::string>{
        "", "box::constructor", "box::get", "box::destructor", "release step of box", "release an object", "release a value", "release a function value", "release a value of the host", "<host func(other) -> i32>",
        "release step of other", "other::destructor", "release a text"
    }));
    //without the attribute, nothing is left
    EXPECT_EQ(get_remaining_names(source), (std::set<std::string>{""}));
}
