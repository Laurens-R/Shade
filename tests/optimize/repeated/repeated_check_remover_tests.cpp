//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/repeated/repetition_remover.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>
#include <tests/optimize/repeated/repeated_code.hpp>

using shade::bytecode_type;

//the error has the position of the first one
TEST(repeated_check_remover, first_check_stays) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}}, [](built_function &test) {
        for (const uint32_t line : {5, 6}) {
            test.builder.set_position({.file = shade::file_number{0}, .line = line});
            test.builder.checks.check_null(test.parameter(0));
            test.builder.checks.check_bounds(test.parameter(1), test.parameter(2));
        }

        test.builder.checks.check_bounds(test.parameter(2), test.parameter(1));
    }), "check_null %0 at 0:5\ncheck_bounds %1, %2 at 0:5\ncheck_bounds %2, %1 at 0:6\n");
}

TEST(repeated_check_remover, check_of_only_one_path_does_not_count) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::address}});
    auto &builder = test.builder;
    test.set_position();
    const auto first = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.branch(test.parameter(0), {.block = first, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(first);
    builder.checks.check_null(test.parameter(1));
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.checks.check_null(test.parameter(1));
    builder.block_ends.return_values();

    expect_optimized(test.program, shade::repetition_remover::run, R"(

  block 0 (%0: bool, %1: address):
    branch %0, block 1, block 2

  block 1:
    check_null %1 at 0:12
    jump block 2

  block 2:
    check_null %1 at 0:12
    return
)");
}
