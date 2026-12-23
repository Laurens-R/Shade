//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <backend/backend_exception.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;


TEST(call_lowering, recursion) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto recurse = builder.add_block();
    const auto end = builder.add_block();
    const auto n = builder.get_parameter(block_number{0}, 0);
    const auto one = builder.constants.integer(bytecode_type::i64, 1);
    builder.block_ends.branch(builder.comparisons.less_signed(one, n), {recurse, {}}, {end, {}});
    builder.set_block(recurse);
    const auto rest = builder.calls.call(function, {builder.integers.subtract(n, one)});
    builder.block_ends.return_values({builder.integers.multiply(n, rest[0])});
    builder.set_block(end);
    builder.block_ends.return_values({one});
    program.generate();

    EXPECT_EQ(program.run({10}), std::vector<uint64_t>{3628800});
}

TEST(call_lowering, call_address) {
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto callee = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    program.program.signatures.push_back(program.program.functions[1].signature);
    function_builder caller_builder(program.program, caller);
    caller_builder.block_ends.return_values(caller_builder.calls.call_address(caller_builder.constants.function_address(callee), shade::signature_number{0}, {caller_builder.get_parameter(block_number{0}, 0)}));
    function_builder builder(program.program, callee);
    builder.block_ends.return_values({builder.integers.negate(builder.get_parameter(block_number{0}, 0))});
    program.generate();

    EXPECT_EQ(program.run({5}), std::vector<uint64_t>{0xFFFF'FFFB});
}

TEST(call_lowering, call_external_is_not_supported) {
    executed_program program;
    program.program.external_functions.push_back({.path = "f", .library = {}, .name = {}, .signature = {}});
    const auto function = program.add_function({});
    function_builder builder(program.program, function);
    (void) builder.calls.call_external(shade::external_function_number{0}, {});
    builder.block_ends.return_values();

    EXPECT_THROW(program.generate(), shade::backend_exception);
}
