//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/lowering/argument_copier.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>

#include "../machine/generated_code.hpp"

using shade::machine_type;

namespace {
    /// Copies four registers with the values 0 to 3 at the same time. Each number is the source of the register at its index.
    std::vector<uint64_t> copy_registers(const std::vector<size_t> &sources) {
        generated_code code([&sources](generated_code &code) {
            std::vector<shade::machine_register> registers;
            std::vector<shade::machine_register> arguments;

            for (size_t index = 0; index < sources.size(); index++) {
                registers.push_back(code.create(machine_type::i64));
                code.code.values.constant(registers.back(), index);
            }

            for (const auto source : sources) {
                arguments.push_back(registers[source]);
            }

            shade::argument_copier::copy(code.code, registers, arguments);

            for (size_t index = 0; index < registers.size(); index++) {
                code.store_result(index, registers[index]);
            }
        });

        return code.run({}, sources.size());
    }
}

TEST(argument_copier, every_combination) {
    //four registers have 256 combinations, with every kind of chain and circle
    for (size_t combination = 0; combination < 256; combination++) {
        const std::vector sources{combination % 4, combination / 4 % 4, combination / 16 % 4, combination / 64};

        EXPECT_EQ(copy_registers(sources), std::vector<uint64_t>(sources.begin(), sources.end())) << combination;
    }
}

TEST(argument_copier, circle_of_floating_point_numbers) {
    generated_code code([](generated_code &code) {
        const auto first = code.argument(0, machine_type::f64);
        const auto second = code.argument(1, machine_type::f64);
        shade::argument_copier::copy(code.code, {first, second}, {second, first});
        code.store_result(0, first);
        code.store_result(1, second);
    });

    EXPECT_EQ(code.run({5, 6}, 2), (std::vector<uint64_t>{6, 5}));
}
