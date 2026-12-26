//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXECUTED_PROGRAM_HPP
#define SHADE_EXECUTED_PROGRAM_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/execution_error.hpp>
#include <compiler/backend/execution_result.hpp>
#include <compiler/backend/external_target.hpp>
#include <compiler/backend/runtime_function_table.hpp>
#include <compiler/backend/targets/native/machine_code_generator.hpp>
#include <compiler/backend/targets/native/machine_program.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/function_signature.hpp>

/// A program in bytecode that a test fills with the `function_builder`, and then runs.
struct executed_program {
    shade::bytecode_program program{.files = {"main.shade"}};
    std::unique_ptr<shade::machine_program> machine;

    shade::function_number add_function(shade::function_signature signature) {
        program.functions.push_back({.name = "function_" + std::to_string(program.functions.size()), .signature = std::move(signature)});

        return shade::create_number<shade::function_number>(program.functions.size() - 1);
    }

    /// Checks the bytecode and makes machine code of it.
    void generate(const std::vector<shade::external_target> &targets = {}, const shade::runtime_function_table &runtime_functions = {}) {
        ASSERT_EQ(shade::bytecode_verifier::find_declaration_error(program).value_or(""), "");

        for (const auto &function : program.functions) {
            ASSERT_EQ(shade::bytecode_verifier::find_error(program, function).value_or(""), "");
        }

        machine = shade::machine_code_generator::generate(program, targets, nullptr, runtime_functions);
    }

    /// Runs a function that has to finish, and returns its results.
    std::vector<uint64_t> run(const std::vector<uint64_t> &arguments, const shade::function_number function = {}) {
        std::vector<uint64_t> results(program.functions[shade::get_index(function)].signature.results.size());
        EXPECT_EQ(machine->call(function, arguments, results), shade::execution_result{});

        return results;
    }

    /// Runs a function that ends the program.
    shade::execution_result run_to_end(const std::vector<uint64_t> &arguments, const shade::function_number function = {}) const {
        std::vector<uint64_t> results(program.functions[shade::get_index(function)].signature.results.size());

        return machine->call(function, arguments, results);
    }
};

/// The result of a function that causes a runtime error in file 0.
inline shade::execution_result create_error(const shade::execution_error_kind kind, const uint32_t line) {
    return {.kind = shade::execution_result_kind::runtime_error, .exit_code = 0, .error = {.kind = kind, .position = {.file = shade::file_number{0}, .line = line}}};
}

#endif //SHADE_EXECUTED_PROGRAM_HPP
