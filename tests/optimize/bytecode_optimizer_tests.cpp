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
