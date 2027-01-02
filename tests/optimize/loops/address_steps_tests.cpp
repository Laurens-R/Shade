//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/address_steps.hpp>
#include <compiler/frontend/optimize/register_definitions.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>

using shade::bytecode_type;
using shade::register_number;

namespace {
    /// The step of the address that is made in each round of a loop, from an address and the counter. The step of the counter is 3.
    std::optional<int64_t> find_step(const std::function<register_number(shade::function_builder &, register_number address, register_number counter)> &get_address, const bytecode_type type = bytecode_type::i64) {
        built_function test({.parameters = {bytecode_type::address}});
        auto &constants = test.builder.constants;
        register_number address{};
        add_loop(test.builder, {.start = constants.integer(type, 0), .limit = constants.integer(type, 99), .step = 3}, [&](const register_number counter) { address = get_address(test.builder, test.parameter(0), counter); });
        test.builder.block_ends.return_values();
        const shade::loop_structure loops(test.function(), std::numeric_limits<size_t>::max());
        const shade::counted_loops counted(test.function(), loops);
        const shade::register_definitions definitions(test.function());

        return shade::address_steps(test.function(), loops, counted, definitions).get_step(address, 0);
    }
}

TEST(address_steps, elements_and_offsets) {
    EXPECT_EQ(find_step([](shade::function_builder &, const register_number address, register_number) { return address; }), 0);
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) { return builder.constants.offset_address(builder.constants.element_address(address, counter, 24), 8); }), 72);
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) { return builder.constants.element_address(address, builder.conversions.extend_signed(counter, bytecode_type::i64), 8); }, bytecode_type::i32), 24);
}

TEST(address_steps, calculated_index) {
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) {
        const auto index = builder.integers.add(builder.integers.multiply(counter, builder.constants.integer(bytecode_type::i64, 10)), counter);

        return builder.constants.element_address(address, index, 8);
    }), 264);
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) { return builder.constants.element_address(address, builder.integers.subtract(builder.constants.integer(bytecode_type::i64, 50), counter), 8); }), -24);
}

TEST(address_steps, step_that_is_not_known) {
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) { return builder.constants.element_address(address, builder.integers.multiply(counter, counter), 8); }), std::nullopt);
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, register_number) { return builder.memory.load(bytecode_type::address, address); }), std::nullopt);
    //so large that a multiplication would not fit
    EXPECT_EQ(find_step([](shade::function_builder &builder, const register_number address, const register_number counter) { return builder.constants.element_address(address, counter, uint64_t{1} << 40); }), std::nullopt);
}
