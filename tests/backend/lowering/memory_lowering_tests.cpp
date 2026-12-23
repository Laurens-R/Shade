//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;


TEST(memory_lowering, copy_memory_with_overlap) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}});
    function_builder builder(program.program, function);
    builder.memory.copy_memory(builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1), builder.get_parameter(block_number{0}, 2));
    builder.block_ends.return_values();
    program.generate();
    std::string forward = "abcdefgh";
    std::string backward = "abcdefgh";
    (void) program.run({reinterpret_cast<uint64_t>(forward.data() + 2), reinterpret_cast<uint64_t>(forward.data()), 6});
    (void) program.run({reinterpret_cast<uint64_t>(backward.data()), reinterpret_cast<uint64_t>(backward.data() + 2), 6});

    EXPECT_EQ(forward, "ababcdef");
    EXPECT_EQ(backward, "cdefghgh");
}

TEST(memory_lowering, clear_memory) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::i64}});
    function_builder builder(program.program, function);
    builder.memory.clear_memory(builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1));
    builder.block_ends.return_values();
    program.generate();
    std::vector<uint8_t> bytes(10, 0xFF);
    (void) program.run({reinterpret_cast<uint64_t>(bytes.data() + 1), 7});

    EXPECT_EQ(bytes, (std::vector<uint8_t>{0xFF, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF}));
}

TEST(memory_lowering, addresses_of_fields_and_elements) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto element = builder.constants.element_address(builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1), 8);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, builder.constants.offset_address(element, 4))});
    program.generate();
    const std::vector<int32_t> values{0, 1, 2, 3, 4, 5};

    EXPECT_EQ(program.run({reinterpret_cast<uint64_t>(values.data()), 2}), std::vector<uint64_t>{5});
}
