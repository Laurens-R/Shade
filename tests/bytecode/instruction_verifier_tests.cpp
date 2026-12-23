//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "built_function.hpp"

using shade::bytecode_type;
using shade::data_number;
using shade::external_function_number;
using shade::file_number;
using shade::function_number;
using shade::opcode;
using shade::position_number;
using shade::register_number;
using shade::runtime_error_kind;
using shade::signature_number;
using shade::slot_number;
using shade::variable_number;

namespace {
    using change = std::function<void(built_function &)>;

    /// The error after an `add` of two parameters has been changed.
    std::string find_error_in_add(const change &change_function) {
        built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}});
        test.builder.integers.add(test.parameter(0), test.parameter(1));
        change_function(test);
        test.builder.block_ends.return_values();

        return test.find_error();
    }

    /// The error after a `check_divisor` of a parameter has been changed.
    std::string find_error_in_check(const change &change_function) {
        built_function test({.parameters = {bytecode_type::i32}});
        test.set_position();
        test.builder.checks.check_divisor(test.parameter(0));
        change_function(test);
        test.builder.block_ends.return_values();

        return test.find_error();
    }
}

TEST(instruction_verifier, correct_instructions) {
    const change no_change = [](built_function &) {
    };

    EXPECT_EQ(find_error_in_add(no_change), "");
    EXPECT_EQ(find_error_in_check(no_change), "");
}

TEST(instruction_verifier, operands) {
    const std::vector<std::pair<change, std::string>> cases = {
        {[](built_function &test) {
            test.last_instruction().first_operand = 1;
        }, "The operands are outside the list of operands."},
        {[](built_function &test) {
            test.last_instruction().first_operand = 0xFFFFFFFF;
        }, "The operands are outside the list of operands."},
        {[](built_function &test) {
            test.function().operands[1] = register_number{3};
        }, "An operand refers to a register that does not exist."},
        {[](built_function &test) {
            test.last_instruction().operand_count = 1;
        }, "The number of operands is not correct."}
    };

    for (const auto &[change_function, message] : cases) {
        EXPECT_EQ(find_error_in_add(change_function), "Block 0, instruction 0 (add): " + message);
    }
}

TEST(instruction_verifier, results) {
    const std::vector<std::pair<change, std::string>> cases = {
        {[](built_function &test) {
            test.last_instruction().result_count = 0;
        }, "The number of results is not correct."},
        {[](built_function &test) {
            test.last_instruction().result_count = 2;
        }, "The number of results is not correct."},
        {[](built_function &test) {
            test.last_instruction().result = register_number{3};
        }, "A result refers to a register that does not exist."},
        {[](built_function &test) {
            test.last_instruction().result = shade::no_register;
        }, "A result refers to a register that does not exist."}
    };

    for (const auto &[change_function, message] : cases) {
        EXPECT_EQ(find_error_in_add(change_function), "Block 0, instruction 0 (add): " + message);
    }
}

TEST(instruction_verifier, result_of_an_instruction_without_results) {
    const auto error = find_error_in_check([](built_function &test) {
        test.last_instruction().result = register_number{0};
        test.last_instruction().result_count = 1;
    });

    EXPECT_EQ(error, "Block 0, instruction 0 (check_divisor): The number of results is not correct.");
}

TEST(instruction_verifier, results_of_a_call) {
    built_function test({.parameters = {}, .results = {bytecode_type::i32, bytecode_type::i64}});
    test.set_position();
    const auto results = test.builder.calls.call(function_number{0}, {});
    test.last_instruction().result_count = 3;
    test.function().register_types.push_back(bytecode_type::i32);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call): The number of results is not correct.");

    test.function().blocks[0].instructions[0].result_count = 2;
    test.function().blocks[0].instructions[0].result = register_number{2};
    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call): A result refers to a register that does not exist.");

    test.function().register_types.pop_back();
    test.function().blocks[0].instructions[0].result = register_number{0};
    EXPECT_EQ(test.find_error(), "");
}

TEST(instruction_verifier, references_that_do_not_exist) {
    const std::vector<std::pair<change, std::string>> cases = {
        {[](built_function &test) {
            test.builder.constants.slot_address(slot_number{0});
        }, "(slot_address): The stack slot does not exist."},
        {[](built_function &test) {
            test.builder.constants.variable_address(variable_number{0});
        }, "(variable_address): The module variable does not exist."},
        {[](built_function &test) {
            test.builder.constants.data_address(data_number{0});
        }, "(data_address): The constant data does not exist."},
        {[](built_function &test) {
            test.builder.constants.function_address(function_number{1});
        }, "(function_address): The function does not exist."},
        {[](built_function &test) {
            test.builder.calls.call(function_number{0}, {test.parameter(0), test.parameter(1)});
        }, "(call): The function does not exist."},
        {[](built_function &test) {
            test.builder.calls.call_address(test.parameter(0), signature_number{0}, {});
        }, "(call_address): The signature does not exist."},
        {[](built_function &test) {
            test.builder.calls.call_external(external_function_number{0}, {});
        }, "(call_external): The external function does not exist."},
        {[](built_function &test) {
            test.builder.checks.check(test.parameter(1), runtime_error_kind::negative_size);
        }, "(check): The runtime error does not exist."}
    };

    for (const auto &[add_instruction, message] : cases) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::boolean}});
        test.set_position();
        //the builder needs the signature of a call, so everything exists until the instruction is added
        test.program.signatures.emplace_back();
        test.program.external_functions.emplace_back();
        add_instruction(test);
        test.builder.block_ends.return_values();
        test.program.signatures.clear();
        test.program.external_functions.clear();

        auto &instruction = test.function().blocks[0].instructions[0];

        if (instruction.operation == opcode::call) {
            instruction.reference = 1;
        } else if (instruction.operation == opcode::check) {
            instruction.reference = shade::runtime_error_kind_count;
        }

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 " + message);
    }
}

TEST(instruction_verifier, references_that_exist) {
    built_function test({.parameters = {bytecode_type::boolean}});
    test.set_position();
    test.program.module_variables.push_back({.path = "main.counter", .size = 4, .alignment = 4});
    test.program.constant_data.emplace_back("text");
    test.builder.constants.slot_address(test.builder.add_slot(4, 4));
    test.builder.constants.variable_address(variable_number{0});
    test.builder.constants.data_address(data_number{0});
    test.builder.constants.function_address(function_number{0});
    test.builder.checks.check(test.parameter(0), runtime_error_kind::variable_without_value);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "");
}

TEST(instruction_verifier, positions) {
    const std::vector<std::pair<change, std::string>> cases = {
        {[](built_function &test) {
            test.last_instruction().position = shade::no_position;
        }, "The instruction has no position."},
        {[](built_function &test) {
            test.last_instruction().position = position_number{1};
        }, "The position does not exist."},
        {[](built_function &test) {
            test.function().positions[0].file = file_number{1};
        }, "The file of the position does not exist."}
    };

    for (const auto &[change_function, message] : cases) {
        EXPECT_EQ(find_error_in_check(change_function), "Block 0, instruction 0 (check_divisor): " + message);
    }
}

TEST(instruction_verifier, position_of_an_instruction_without_runtime_error) {
    const auto error = find_error_in_add([](built_function &test) {
        test.function().positions.push_back({.file = file_number{0}, .line = 12});
        test.last_instruction().position = position_number{0};
    });

    EXPECT_EQ(error, "Block 0, instruction 0 (add): The instruction cannot have a position.");
}

TEST(instruction_verifier, types_are_checked_by_the_domain) {
    const auto error = find_error_in_add([](built_function &test) {
        test.last_instruction().type = bytecode_type::f32;
    });

    EXPECT_EQ(error, "Block 0, instruction 0 (add): The type must be an integer.");
}
