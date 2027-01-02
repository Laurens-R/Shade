//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <string>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compiler.hpp>
#include <compiler/frontend/emit/bytecode_limit_check.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "../bytecode/built_function.hpp"

using shade::compiler;

namespace {
    std::string repeat(const std::string &text, const size_t count) {
        std::string result;

        for (size_t index = 0; index < count; ++index) {
            result += text;
        }

        return result;
    }

    /// The errors of the compiler, one on each line.
    std::string get_errors(const std::string &source) {
        compiler compiler;
        static_cast<void>(compiler.compile_from_source(shade::cstring(source)));
        std::string errors;

        for (const auto &error : compiler.get_errors()) {
            errors += std::to_string(error.position.line) + ":" + std::to_string(error.position.column) + " " + error.message.to_std_string() + "\n";
        }

        return errors;
    }

    //`a = 1;` is a constant, an address and a store with two operands
    constexpr size_t assignment_size = 5;
    constexpr size_t maximum_size = 32'768;
    //the return, and the zero that a variable gets at its declaration
    constexpr size_t other_size = 1 + assignment_size;
}

TEST(bytecode_limit_check, function) {
    const size_t largest_count = (maximum_size - other_size) / assignment_size;

    EXPECT_EQ(get_errors("func test() {\ni32 a;\n" + repeat("a = 1;", largest_count) + "\n}"), "");
    EXPECT_EQ(get_errors("func test() {\ni32 a;\n" + repeat("a = 1;", largest_count + 1) + "\n}"), "4:1 The function `test` is too large. The size is " + std::to_string((largest_count + 1) * assignment_size + other_size) + ", and at most 32768 is possible.\n");
}

//the test is not in the bytecode, so the functions after it have another number than in the source
TEST(bytecode_limit_check, function_after_a_test_that_is_left_out) {
    const auto errors = get_errors("@test func first() { }\nfunc second() {\ni32 a;\n" + repeat("a = 1;", maximum_size / assignment_size + 1) + "\n}");

    EXPECT_TRUE(errors.starts_with("5:1 The function `second` is too large.")) << errors;
    EXPECT_EQ(errors.find("first"), std::string::npos) << errors;
}

//the name and the place of the function around it mean nothing to the user
TEST(bytecode_limit_check, external_function_as_a_value) {
    std::string parameters = "string a0";

    for (size_t index = 1; index < 1'500; ++index) {
        parameters += ", string a" + std::to_string(index);
    }

    const auto errors = get_errors("@external_host\nfunc draw(" + parameters + ");\nvar f := draw;");

    EXPECT_TRUE(errors.starts_with("2:6 The function `draw` is too large.")) << errors;
    EXPECT_EQ(errors.find("value of"), std::string::npos) << errors;
}

//nothing in the source calls it, but the host could make a value of it
TEST(bytecode_limit_check, function_type_for_the_host) {
    //two registers for each parameter, the object and the call for both, and a return
    std::string parameters = "string";

    for (size_t index = 1; index < maximum_size / 2; ++index) {
        parameters += ",string";
    }

    EXPECT_EQ(get_errors("struct s { ref func(" + parameters + ") f; }"), "0:0 The call of a function type that the host can use is too large. The size is 32771, and at most 32768 is possible.\n");
}

TEST(bytecode_limit_check, module_level_statements) {
    const auto errors = get_errors("func test() { }\ni32 a = 1;\n" + repeat("a = 1;", maximum_size / assignment_size));

    EXPECT_TRUE(errors.starts_with("2:")) << errors;
    EXPECT_NE(errors.find("All module-level statements together are too large."), std::string::npos) << errors;
}

TEST(bytecode_limit_check, instance_is_reported_where_it_is_used) {
    const auto errors = get_errors("func test<T>() {\ni32 a;\n" + repeat("a = 1;", maximum_size / assignment_size + 1) + "\n}\n\ntest<i32>();");

    EXPECT_TRUE(errors.starts_with("6:1 The function `test<i32>` is too large.")) << errors;
}

TEST(bytecode_limit_check, variables_of_modules) {
    EXPECT_EQ(get_errors("u8[1073741824] a;"), "");
    EXPECT_EQ(get_errors("u8[1073741825] a;"), "1:16 There is no room for this variable. The variables of all modules can take at most 1073741824 bytes together.\n");
    EXPECT_EQ(get_errors("u8[1073741820] a;\nmodule m { u8 b;\ni32 c; }"), "3:5 There is no room for this variable. The variables of all modules can take at most 1073741824 bytes together.\n");
}

TEST(bytecode_limit_check, struct_with_too_many_owned_fields) {
    std::string fields;

    for (size_t index = 0; index < 3000; ++index) {
        fields += "owned ref part field" + std::to_string(index) + ";";
    }

    EXPECT_EQ(get_errors("struct part { }\nstruct whole { " + fields + " } func test() { whole a; }"), "2:8 The struct `whole` has too many fields that must be released.\n");
    //the name is that of the instance, and the place that of the struct in the source
    EXPECT_EQ(get_errors("struct part { }\nmodule m {\nstruct whole<T> { T x; " + fields + " } }\nfunc test() { owned ref m::whole<i32> a; }"), "3:8 The struct `m::whole<i32>` has too many fields that must be released.\n");
}

TEST(bytecode_limit_check, struct_with_too_many_strings) {
    std::string fields;

    for (size_t index = 0; index < 9000; ++index) {
        fields += "string field" + std::to_string(index) + ";";
    }

    //the function that shares the texts is too large as well, but that is the same error
    EXPECT_EQ(get_errors("\nstruct whole { " + fields + " } func test(whole a) { whole b = a; }"), "2:8 The struct `whole` has too many fields that must be released.\n");
}

TEST(bytecode_limit_check, struct_with_too_many_default_values) {
    std::string fields;

    for (size_t index = 0; index < 9000; ++index) {
        fields += "i32 field" + std::to_string(index) + " = 5;";
    }

    EXPECT_EQ(get_errors("\nstruct whole { " + fields + " }"), "2:8 The struct `whole` has too many fields with a default value.\n");
}

TEST(bytecode_limit_check, too_many_variables_of_modules_to_release) {
    const auto declare = [](const size_t count) {
        std::string variables;

        for (size_t index = 0; index < count; ++index) {
            variables += "owned ref part variable" + std::to_string(index) + ";";
        }

        return "struct part { destructor() { } }\n" + variables;
    };

    EXPECT_EQ(get_errors(declare(1000)), "");
    const auto errors = get_errors(declare(3000));
    EXPECT_TRUE(errors.starts_with("2:16 The code that releases the variables of all modules is too large.")) << errors;
    EXPECT_EQ(std::ranges::count(errors, '\n'), 1) << errors;
}

TEST(bytecode_limit_check, program_with_many_empty_functions) {
    //each one is a return, and 8 for the function itself. The last one has 7 more instructions, which makes it exactly the largest program.
    built_function empty;
    empty.builder.block_ends.return_values();
    built_function last;

    for (size_t index = 0; index < 7; ++index) {
        last.builder.constants.boolean(true);
    }

    last.builder.block_ends.return_values();
    shade::bytecode_program program;
    program.functions.assign(466'032, empty.function());
    program.functions.push_back(last.function());
    shade::compile_context context;
    shade::bytecode_limit_check::check(context, program);
    EXPECT_TRUE(context.get_errors().empty());

    program.functions.push_back(empty.function());
    shade::bytecode_limit_check::check(context, program);
    ASSERT_EQ(context.get_errors().size(), 1);
    //the program has no place in the source
    EXPECT_EQ(context.get_errors()[0].position.line, 0);
    EXPECT_EQ(context.get_errors()[0].message.to_std_string(), "The program is too large. The size is 4194313, and at most 4194304 is possible.");
}
