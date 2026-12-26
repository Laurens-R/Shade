//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REPEATED_CODE_HPP
#define SHADE_REPEATED_CODE_HPP

#include <functional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <compiler/frontend/optimize/repeated/repetition_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <tests/bytecode/built_function.hpp>

/// The code of block 0 without its last instruction, after the repeated instructions have been removed. If the function has no results, its end does not have to be added.
inline std::string remove_repetitions(shade::function_signature signature, const std::function<void(built_function &)> &add_code) {
    built_function test(std::move(signature));
    test.set_position();
    add_code(test);

    if (!test.builder.is_block_ended()) {
        test.builder.block_ends.return_values();
    }

    EXPECT_EQ(test.find_error(), "");
    shade::repetition_remover::run(test.function());
    shade::function_rewriter::renumber(test.function());
    EXPECT_EQ(test.find_error(), "");

    std::string text;
    const auto &instructions = test.function().blocks[0].instructions;

    for (size_t index = 0; index + 1 < instructions.size(); ++index) {
        text += shade::bytecode_printer::print(test.function(), instructions[index]) + "\n";
    }

    return text;
}

#endif //SHADE_REPEATED_CODE_HPP
