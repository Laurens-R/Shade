//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_OPTIMIZED_FUNCTION_HPP
#define SHADE_OPTIMIZED_FUNCTION_HPP

#include <functional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>

/// Runs passes on a function, and compares the text of its blocks and slots. The bytecode must be correct before and after it.
inline void expect_optimized(shade::bytecode_program &program, const std::function<void(shade::bytecode_function &)> &run_passes, const std::string_view text, const shade::function_number number = {}) {
    auto &function = program.functions[shade::get_index(number)];
    ASSERT_EQ(shade::bytecode_verifier::find_error(program, function).value_or(""), "");

    run_passes(function);
    shade::function_rewriter::renumber(function);
    EXPECT_EQ(shade::bytecode_verifier::find_error(program, function).value_or(""), "");

    //the first line has the name and the types, which never change
    const auto printed = shade::bytecode_printer::print(program, number);
    EXPECT_EQ("\n" + printed.substr(printed.find('\n') + 1), text);
}

#endif //SHADE_OPTIMIZED_FUNCTION_HPP
