//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_function_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_builder.hpp>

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

    std::vector<std::string> get_names(const bytecode_program &program) {
        std::vector<std::string> names;

        for (const auto &function : program.functions) {
            names.push_back(function.name);
        }

        return names;
    }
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

TEST(unused_function_remover, functions_for_the_host_and_the_runtime) {
    //each odd number has a use
    auto program = create_program(24);
    program.start_function = function_number{1};
    program.end_function = function_number{3};
    program.release_object_function = function_number{5};
    program.release_value_function = function_number{7};
    program.release_function_value_function = function_number{9};
    program.release_host_value_function = function_number{11};
    program.callable_functions = {{.function = function_number{13}}};
    program.function_types = {{.name = "func()", .function = function_number{15}}};
    program.structs = {{.path = "box", .step_function = function_number{17}, .step_count = 1, .constructors = {{.function = function_number{19}}, {.function = function_number{21}}}, .zero_value_function = function_number{23}}};

    shade::unused_function_remover::run(program);

    EXPECT_EQ(get_names(program), (std::vector<std::string>{"1", "3", "5", "7", "9", "11", "13", "15", "17", "19", "21", "23"}));
    EXPECT_EQ(program.end_function, function_number{1});
    EXPECT_EQ(program.release_host_value_function, function_number{5});
    EXPECT_EQ(program.callable_functions[0].function, function_number{6});
    EXPECT_EQ(program.function_types[0].function, function_number{7});
    EXPECT_EQ(program.structs[0].step_function, function_number{8});
    EXPECT_EQ(program.structs[0].constructors[1].function, function_number{10});
    EXPECT_EQ(program.structs[0].zero_value_function, function_number{11});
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
