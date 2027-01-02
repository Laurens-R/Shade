//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <algorithm>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/utils/cstring.hpp>
#include <tests/source/source_folder.hpp>

using shade::bytecode_program;
using shade::compile_options;

namespace {
    bytecode_program compile(const std::string_view source, const compile_options &options) {
        SCOPED_TRACE(source);
        shade::compiler compiler;
        auto program = compiler.compile_from_source(shade::cstring(source), options);
        EXPECT_TRUE(program.has_value());
        EXPECT_EQ(program ? shade::bytecode_verifier::find_error(*program).value_or("") : "", "");

        return program.value_or(bytecode_program());
    }

    /// The path and the line of each test, such as `m::f:2 g:3`.
    std::string describe_tests(const bytecode_program &program) {
        std::string text;

        for (const auto &test : program.tests) {
            EXPECT_EQ(program.functions[get_index(test.function)].name, test.path);
            text += (text.empty() ? "" : " ") + test.path + ":" + std::to_string(test.position.line);
        }

        return text;
    }

    const shade::bytecode_function *find_function(const bytecode_program &program, const std::string_view name) {
        const auto function = std::ranges::find(program.functions, name, &shade::bytecode_function::name);

        return function == program.functions.end() ? nullptr : &*function;
    }

    bool has_function(const bytecode_program &program, const std::string_view name) {
        return find_function(program, name) != nullptr;
    }
}

//see /docs/runtime/testing.md#a-test-build
TEST(tested_functions, order_of_the_source) {
    constexpr std::string_view source = "@test func z() { }\nmodule m { @test\nprivate func b() { } }\n@test func a() { }\nmodule m { @test func a() { } }";

    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        EXPECT_EQ(describe_tests(compile(source, {.is_debug_build = is_debug_build, .is_test_build = true})), "z:1 m::b:3 a:4 m::a:5");
    }
}

TEST(tested_functions, other_builds) {
    constexpr std::string_view source = "func helper() { } @test func f() { ref func() -> i32 g := () -> i32 { return 1; }; g(); helper(); }";

    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        const auto program = compile(source, {.is_debug_build = is_debug_build});
        EXPECT_FALSE(program.is_test_build);
        EXPECT_TRUE(program.tests.empty());
        EXPECT_FALSE(has_function(program, "f"));
    }

    //`helper` and the start function: the lambda belongs to the test
    const auto debug_program = compile(source, {.is_debug_build = true});
    EXPECT_EQ(std::ranges::count_if(debug_program.functions, [](const shade::bytecode_function &function) { return !function.name.empty(); }), 1);
}

TEST(tested_functions, host) {
    const auto program = compile("@test func f() { } func g() { }", {.is_debug_build = true, .is_test_build = true});
    ASSERT_EQ(program.callable_functions.size(), 1);
    EXPECT_EQ(program.callable_functions.front().declaration.path, "g");
}

//the tests run instead of it
TEST(tested_functions, main_function) {
    constexpr std::string_view source = "i32 x = 0; func main() { x = 1; } @test func f() { }";

    const auto count_calls = [&](const bool is_test_build) {
        const auto program = compile(source, {.is_debug_build = true, .is_test_build = is_test_build});
        const auto &start = program.functions[get_index(*program.start_function)];

        return std::ranges::count_if(start.blocks.front().instructions, [](const shade::instruction &instruction) { return instruction.operation == shade::opcode::call; });
    };

    EXPECT_EQ(count_calls(false), 1);
    EXPECT_EQ(count_calls(true), 0);
}

//only the tests of the file that is run
TEST(tested_functions, imported_file) {
    const source_folder folder;
    folder.add("main.shade", "import \"library.shade\";\n@test func f() { library::helper(); }");
    folder.add("library.shade", "module library { func helper() { } @test func g() { } }");
    shade::compiler compiler;
    const auto program = compiler.compile_from_path(folder.get_text("main.shade"), {.is_debug_build = true, .is_test_build = true});
    ASSERT_TRUE(program.has_value());
    EXPECT_EQ(describe_tests(*program), "f:2");
    EXPECT_FALSE(has_function(*program, "library::g"));
    EXPECT_TRUE(has_function(*program, "library::helper"));
}

//only the public functions of the file `std/testing.shade` in the lib folder are checks
TEST(tested_functions, checks) {
    const source_folder folder;
    folder.add("lib/std/testing.shade", "module std { module testing { func expect(bool a) { helper(); } private func helper() { } struct s { func m() { } } } }");
    folder.add("main.shade", "import \"std/testing.shade\";\nmodule std { module testing { func other() { } } }\n@test func f() { std::testing::expect(true); std::testing::s v; v.m(); }");

    for (const bool is_test_build : {true, false}) {
        SCOPED_TRACE(is_test_build);
        shade::compiler compiler;
        const auto program = compiler.compile_from_path(folder.get_text("main.shade"), {.is_debug_build = true, .is_test_build = is_test_build, .import_folder = folder.get("lib")});
        ASSERT_TRUE(program.has_value());
        ASSERT_TRUE(has_function(*program, "std::testing::expect"));
        EXPECT_TRUE(find_function(*program, "std::testing::expect")->reports_at_caller);
        EXPECT_FALSE(find_function(*program, "std::testing::helper")->reports_at_caller);
        EXPECT_FALSE(find_function(*program, "std::testing::s::m")->reports_at_caller);
        EXPECT_FALSE(find_function(*program, "std::testing::other")->reports_at_caller);
    }
}
