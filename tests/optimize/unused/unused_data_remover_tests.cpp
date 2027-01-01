//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_data_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/external_function.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;

TEST(unused_data_remover, texts_and_signatures) {
    built_function test({.parameters = {bytecode_type::address}});
    test.set_position();
    test.program.constant_data = {"unused", "first", "also unused", "second"};
    test.program.signatures = {{.results = {bytecode_type::i32}}, {}};
    test.builder.constants.data_address(shade::data_number{3});
    test.builder.constants.data_address(shade::data_number{1});
    test.builder.calls.call_address(test.parameter(0), shade::signature_number{1}, {});
    test.builder.block_ends.return_values();

    shade::unused_data_remover::run(test.program);

    EXPECT_EQ(test.program.constant_data, (std::vector<std::string>{"first", "second"}));
    EXPECT_EQ(test.program.signatures, (std::vector<shade::function_signature>{{}}));
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 1);
    EXPECT_EQ(test.function().blocks[0].instructions[1].reference, 0);
    EXPECT_EQ(test.function().blocks[0].instructions[2].reference, 0);
    EXPECT_EQ(test.find_error(), "");
}

TEST(unused_data_remover, simd_rows) {
    built_function test;
    std::vector<std::vector<uint8_t>> rows;

    for (const uint8_t value : {1, 2, 3, 0}) {
        rows.emplace_back(value == 0 ? 2 : 16, value);
        test.program.simd_rows.add(rows.back());
    }

    const auto value = test.builder.simd.constant(shade::bytecode_type::i64x2, rows[2]);
    test.builder.simd.shuffle(value, value, rows[3]);
    test.builder.simd.constant(shade::bytecode_type::i64x2, rows[0]);
    test.builder.block_ends.return_values();

    shade::unused_data_remover::run(test.program);

    EXPECT_EQ(test.program.simd_rows.rows, (std::vector<std::vector<uint8_t>>{rows[0], rows[2], rows[3]}));
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 1);
    EXPECT_EQ(test.function().blocks[0].instructions[1].reference, 2);
    EXPECT_EQ(test.function().blocks[0].instructions[2].reference, 0);
    EXPECT_EQ(test.find_error(), "");
}

TEST(unused_data_remover, external_functions) {
    using shade::external_function_kind;

    built_function test;
    test.set_position();
    test.program.external_functions = {
        {.kind = external_function_kind::c_library, .declaration = {.path = "unused_of_c"}},
        {.kind = external_function_kind::host, .declaration = {.path = "unused_of_host"}},
        {.kind = external_function_kind::c_library, .declaration = {.path = "used_of_c"}},
        {.kind = external_function_kind::host, .declaration = {.path = "used_of_host"}}
    };
    test.builder.calls.call_external(shade::external_function_number{3}, {});
    test.builder.calls.call_external(shade::external_function_number{2}, {});
    test.builder.block_ends.return_values();

    shade::unused_data_remover::run(test.program);

    //a function of the host stays, because `load` reports one that is missing
    std::vector<std::string> paths;

    for (const auto &function : test.program.external_functions) {
        paths.push_back(function.declaration.path);
    }

    EXPECT_EQ(paths, (std::vector<std::string>{"unused_of_host", "used_of_c", "used_of_host"}));
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 2);
    EXPECT_EQ(test.function().blocks[0].instructions[1].reference, 1);
}
