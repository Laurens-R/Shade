//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SIMPLIFIED_VALUE_HPP
#define SHADE_SIMPLIFIED_VALUE_HPP

#include <functional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <compiler/frontend/optimize/unused/unused_code_remover.hpp>
#include <compiler/frontend/optimize/values/value_simplifier.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>

/// The code of a function that returns one value, after its values have been simplified and the unused ones have been removed. The two parameters %0 and %1 have the type.
inline std::string simplify_value(const shade::bytecode_type type, const shade::bytecode_type result_type, const std::function<shade::register_number(built_function &)> &create_value, const size_t room = shade::limits::maximum_function_size) {
    built_function test({.parameters = {type, type}, .results = {result_type}});
    test.set_position();
    test.builder.block_ends.return_values({create_value(test)});
    EXPECT_EQ(test.find_error(), "");

    shade::value_simplifier::run(test.program, test.function(), room);
    shade::unused_code_remover::run(test.function());
    shade::function_rewriter::renumber(test.function());
    EXPECT_EQ(test.find_error(), "");

    std::string text;

    for (const auto &instruction : test.function().blocks[0].instructions) {
        text += shade::bytecode_printer::print(test.function(), instruction) + "\n";
    }

    return text;
}

#endif //SHADE_SIMPLIFIED_VALUE_HPP
