//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;

namespace {
    constexpr size_t memory_size = 250;

    /// Every size that needs no call, and a few that do.
    std::vector<size_t> get_sizes() {
        std::vector<size_t> sizes;

        for (size_t size = 0; size <= shade::limits::maximum_inline_copy_size + 1; ++size) {
            sizes.push_back(size);
        }

        sizes.push_back(64);

        return sizes;
    }

    /// Bytes that all differ from the ones next to them, and from 0.
    std::array<uint8_t, memory_size> create_bytes() {
        std::array<uint8_t, memory_size> bytes{};
        std::ranges::generate(bytes, [value = 0]() mutable { return static_cast<uint8_t>(value++ % 251 + 1); });

        return bytes;
    }

    /// A function that gets the two addresses and the size. It uses the size itself, or a constant.
    void add_copy(executed_program &program, const size_t size, const bool is_constant) {
        const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}});
        function_builder builder(program.program, function);
        const auto get_parameter = [&](const size_t index) { return builder.get_parameter(block_number{0}, index); };
        builder.memory.copy_memory(get_parameter(0), get_parameter(1), is_constant ? builder.constants.integer(bytecode_type::i64, size) : get_parameter(2));
        builder.block_ends.return_values();
    }
}

TEST(memory_lowering, copy_memory_of_every_size) {
    constexpr size_t source = 80;

    for (const size_t size : get_sizes()) {
        for (const bool is_constant : {true, false}) {
            executed_program program;
            add_copy(program, size, is_constant);
            program.generate();

            //before, after and partly over the source, not aligned, and the same place
            for (const size_t target : {size_t{1}, size_t{144}, source - size / 2, source + size / 2, source - 1, source + 1, source}) {
                auto bytes = create_bytes();
                auto expected = bytes;
                std::memmove(expected.data() + target, expected.data() + source, size);
                (void) program.run({reinterpret_cast<uint64_t>(bytes.data() + target), reinterpret_cast<uint64_t>(bytes.data() + source), size});

                EXPECT_EQ(bytes, expected) << size << " to " << target << (is_constant ? " constant" : "");
            }
        }
    }
}

TEST(memory_lowering, clear_memory_of_every_size) {
    for (const size_t size : get_sizes()) {
        for (const bool is_constant : {true, false}) {
            executed_program program;
            const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::i64}});
            function_builder builder(program.program, function);
            builder.memory.clear_memory(builder.get_parameter(block_number{0}, 0), is_constant ? builder.constants.integer(bytecode_type::i64, size) : builder.get_parameter(block_number{0}, 1));
            builder.block_ends.return_values();
            program.generate();

            for (const size_t target : {size_t{16}, size_t{33}}) {
                auto bytes = create_bytes();
                auto expected = bytes;
                std::fill_n(expected.begin() + static_cast<ptrdiff_t>(target), size, uint8_t{0});
                (void) program.run({reinterpret_cast<uint64_t>(bytes.data() + target), size});

                EXPECT_EQ(bytes, expected) << size << " at " << target << (is_constant ? " constant" : "");
            }
        }
    }
}

TEST(memory_lowering, small_copies_through_slots) {
    //the second slot can be behind a large one, where an instruction does not reach
    for (const size_t first_slot_size : {size_t{8}, size_t{300'000}}) {
        for (const size_t size : get_sizes()) {
            for (const uint64_t distance : {uint64_t{0}, uint64_t{5}, uint64_t{8}}) {
                executed_program program;
                const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i64}});
                function_builder builder(program.program, function);
                auto &constants = builder.constants;
                const auto byte_count = constants.integer(bytecode_type::i64, size);
                const auto first = constants.slot_address(builder.add_slot(first_slot_size, 8));
                builder.memory.store(first, builder.get_parameter(block_number{0}, 2));
                const auto place = constants.offset_address(constants.slot_address(builder.add_slot(80, 8)), distance);
                builder.memory.clear_memory(place, byte_count);
                builder.memory.copy_memory(place, builder.get_parameter(block_number{0}, 1), byte_count);
                builder.memory.copy_memory(builder.get_parameter(block_number{0}, 0), place, byte_count);
                //both the value in memory and the one in a register are still needed after the copies
                builder.block_ends.return_values({builder.integers.add(builder.memory.load(bytecode_type::i64, first), builder.get_parameter(block_number{0}, 2))});
                program.generate();
                auto bytes = create_bytes();
                auto expected = bytes;
                std::memmove(expected.data() + 100, expected.data() + 3, size);

                EXPECT_EQ(program.run({reinterpret_cast<uint64_t>(bytes.data() + 100), reinterpret_cast<uint64_t>(bytes.data() + 3), 21}), std::vector<uint64_t>{42});
                EXPECT_EQ(bytes, expected) << size << " at " << distance;
            }
        }
    }
}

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

TEST(memory_lowering, fields_in_a_slot_and_through_an_address) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address}, .results = {bytecode_type::i64, bytecode_type::i64}});
    function_builder builder(program.program, function);
    auto &memory = builder.memory;
    auto &constants = builder.constants;
    const auto object = builder.get_parameter(block_number{0}, 0);
    const auto slot = constants.slot_address(builder.add_slot(24, 8));
    const auto field = constants.offset_address(slot, 8);
    memory.store(field, constants.integer(bytecode_type::i64, 5), 8);
    memory.store(field, memory.load(bytecode_type::i64, constants.offset_address(object, 8), 8));
    //the address itself is needed here
    memory.copy_memory(constants.offset_address(object, 24), field, constants.integer(bytecode_type::i64, 16));
    builder.block_ends.return_values({memory.load(bytecode_type::i64, slot, 8), memory.load(bytecode_type::i64, slot, 16)});
    program.generate();
    std::vector<uint64_t> object_values{1, 2, 3, 0, 0};

    EXPECT_EQ(program.run({reinterpret_cast<uint64_t>(object_values.data())}), (std::vector<uint64_t>{3, 5}));
    EXPECT_EQ(object_values, (std::vector<uint64_t>{1, 2, 3, 3, 5}));
}

TEST(memory_lowering, characters_of_a_text) {
    executed_program program;
    program.program.constant_data = {"abcdef"};
    const auto function = program.add_function({.parameters = {bytecode_type::i8}, .results = {bytecode_type::i8, bytecode_type::i8}});
    function_builder builder(program.program, function);
    const auto second = builder.constants.offset_address(builder.constants.data_address(shade::data_number{0}), 1);
    const auto first_result = builder.integers.add(builder.memory.load(bytecode_type::i8, second), builder.get_parameter(block_number{0}, 0));
    builder.block_ends.return_values({first_result, builder.memory.load(bytecode_type::i8, builder.constants.offset_address(second, 3))});
    program.generate();

    EXPECT_EQ(program.run({1}), (std::vector<uint64_t>{'c', 'e'}));
}

TEST(memory_lowering, address_far_outside_a_slot) {
    //the check always fails before the load, but its code must still be possible
    for (const bool has_offset_address : {false, true}) {
        executed_program program;
        const auto function = program.add_function({.results = {bytecode_type::i64}});
        function_builder builder(program.program, function);
        const auto slot = builder.constants.slot_address(builder.add_slot(8, 8));
        builder.set_position({.file = shade::file_number{0}, .line = 3});
        builder.checks.check_null(builder.constants.address(0));
        const auto address = has_offset_address ? builder.constants.offset_address(slot, 400'000) : slot;
        builder.block_ends.return_values({builder.memory.load(bytecode_type::i64, address, has_offset_address ? 0 : 400'000)});
        program.generate();

        EXPECT_EQ(program.run_to_end({}), create_error(shade::execution_error_kind::null_value, 3));
    }
}
