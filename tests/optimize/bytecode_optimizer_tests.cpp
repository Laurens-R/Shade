//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <compiler/frontend/optimize/bytecode_optimizer.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/utils/cstring.hpp>
#include <tests/emit/emitted_source.hpp>

namespace {
    /// The text of an optimized function, or nothing if it does not exist anymore.
    std::string optimize(const std::string_view source, const std::string_view path) {
        emitted_source emitted(source);
        shade::bytecode_optimizer::optimize(emitted.program);
        EXPECT_EQ(shade::bytecode_verifier::find_error(emitted.program).value_or(""), "");

        const auto text = emitted.describe(path);

        return text == "<no function>" ? "" : text.substr(text.find('\n'));
    }
}

//the example in /docs/compiler/optimizer.md. Nothing calls the function, but it stays because the host can.
TEST(bytecode_optimizer, example_of_the_design) {
    EXPECT_EQ(optimize("func sum(i32 n) -> i32 {\n    i32 total = 0;\n\n    while (n > 0) {\n        total += n;\n        n--;\n    }\n\n    return total;\n}", "sum"), R"(

  block 0 (%0: i32):
    %1 = constant i32 0
    jump block 1(%0, %1)

  block 1 (%2: i32, %3: i32):
    %4 = less_signed i32 %1, %2
    branch %4, block 2, block 3

  block 2:
    %5 = add i32 %3, %2
    %6 = constant i32 1
    %7 = subtract i32 %2, %6
    jump block 1(%7, %5)

  block 3:
    return %3
)");
}

//the other example in the design. Infinity stays correct, because nothing is calculated.
TEST(bytecode_optimizer, choice_without_a_branch) {
    const std::string_view expected = R"(

  block 0 (%0: f64, %1: f64):
    %2 = float_less f64 %1, %0
    %3 = select f64 %2, %0, %1
    return %3
)";

    EXPECT_EQ(optimize("func largest(f64 a, f64 b) -> f64 { return a > b ? a : b; }", "largest"), expected);
    EXPECT_EQ(optimize("func largest(f64 a, f64 b) -> f64 { f64 result = b; if (a > b) { result = a; } return result; }", "largest"), expected);
}

TEST(bytecode_optimizer, choices_after_each_other) {
    EXPECT_EQ(optimize("func limit(i32 a, i32 low, i32 high) -> i32 { i32 result = a < low ? low : a; return high < result ? high : result; }", "limit"), R"(

  block 0 (%0: i32, %1: i32, %2: i32):
    %3 = less_signed i32 %0, %1
    %4 = select i32 %3, %1, %0
    %5 = less_signed i32 %2, %4
    %6 = select i32 %5, %2, %4
    return %6
)");
}

//a debug build has the same code as the emitter
TEST(bytecode_optimizer, only_in_a_release_build) {
    const shade::cstring source("i32 a = 1 + 2;");
    const auto count_instructions = [&source](const bool is_debug_build) {
        const auto program = shade::compiler().compile_from_source(source, {.is_debug_build = is_debug_build}).value();
        size_t count = 0;

        for (const auto &function : program.functions) {
            for (const auto &block : function.blocks) {
                count += block.instructions.size();
            }
        }

        return count;
    };

    EXPECT_LT(count_instructions(false), count_instructions(true));
}
