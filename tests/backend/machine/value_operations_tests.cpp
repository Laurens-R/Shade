//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/machine_code.hpp>

#include "generated_code.hpp"

using shade::machine_type;

namespace {
    constexpr machine_type all_types[] = {machine_type::i8, machine_type::i16, machine_type::i32, machine_type::i64, machine_type::f32, machine_type::f64};
    constexpr uint64_t bits = 0x8182'8384'8586'8788;

    /// The bits that a value of the type keeps.
    uint64_t get_bits_of(const machine_type type) {
        const auto count = shade::get_bit_count(type);

        return count == 64 ? bits : bits & ((uint64_t{1} << count) - 1);
    }
}

TEST(value_operations, constant_and_copy) {
    for (const auto type : all_types) {
        generated_code code([type](generated_code &code) {
            const auto value = code.create(type);
            const auto copy = code.create(type);
            code.code.values.constant(value, bits);
            code.code.values.copy(copy, value);
            code.store_result(0, copy);
        });

        EXPECT_EQ(code.run({}), std::vector{get_bits_of(type)});
    }
}

TEST(value_operations, load_and_store_at_every_offset) {
    //the last ones do not fit in an instruction of ARM64 or x64
    for (const int64_t offset : std::vector<int64_t>{0, 8, 1, 3, -8, -1, 255, 257, 4095, 4096, 32760, 32768, 65529, 0x1'0000'0000, -0x1'0000'0001}) {
        for (const auto type : all_types) {
            generated_code code([type, offset](generated_code &code) {
                const auto source = code.argument(0, machine_type::i64);
                const auto target = code.argument(1, machine_type::i64);
                const auto value = code.create(type);
                code.code.values.load(value, source, offset);
                code.code.values.store(target, offset, value);
            });
            uint64_t target = 0;
            const auto distance = static_cast<uint64_t>(offset);

            (void) code.run({reinterpret_cast<uint64_t>(&bits) - distance, reinterpret_cast<uint64_t>(&target) - distance});

            EXPECT_EQ(target, get_bits_of(type)) << offset;
        }
    }
}

TEST(value_operations, load_and_store_without_alignment) {
    for (const auto type : all_types) {
        generated_code code([type](generated_code &code) {
            const auto address = code.argument(0, machine_type::i64);
            const auto value = code.create(type);
            code.code.values.load(value, address, 0);
            code.code.values.store(address, 11, value);
        });
        char memory[32] = {};
        std::memcpy(memory + 1, &bits, sizeof(bits));

        (void) code.run({reinterpret_cast<uint64_t>(memory + 1)});

        uint64_t result = 0;
        std::memcpy(&result, memory + 12, sizeof(result));
        EXPECT_EQ(result, get_bits_of(type));
    }
}

TEST(value_operations, slots) {
    generated_code code([](generated_code &code) {
        const auto first_slot = code.code.functions.create_slot(8, 8);
        const auto second_slot = code.code.functions.create_slot(100, 16);
        const auto first = code.create(machine_type::i64);
        const auto second = code.create(machine_type::i64);
        const auto result = code.create(machine_type::i64);
        code.code.values.slot_address(first, first_slot);
        code.code.values.slot_address(second, second_slot);
        code.code.values.store(first, 0, code.argument(0, machine_type::i64));
        code.code.values.store(second, 92, code.argument(1, machine_type::i64));
        code.code.values.load(result, first, 0);
        code.store_result(0, result);
        code.code.values.load(result, second, 92);
        code.store_result(1, result);
        code.store_result(2, second);
    });
    const auto results = code.run({11, 22}, 3);

    EXPECT_EQ(results[0], 11);
    EXPECT_EQ(results[1], 22);
    EXPECT_EQ(results[2] % 16, 0);
}

TEST(value_operations, load_from_a_slot) {
    //the slot after the largest one is too far from the stack pointer for one instruction of ARM64
    for (const uint32_t size : std::vector<uint32_t>{8, 100'000}) {
        for (const auto type : all_types) {
            generated_code code([type, size](generated_code &code) {
                const auto slot = code.code.functions.create_slot(size + 16, 8);
                const auto address = code.create(machine_type::i64);
                const auto first = code.create(type);
                const auto last = code.create(type);
                code.code.values.slot_address(address, slot);
                code.code.values.store(address, 0, code.argument(0, machine_type::i64));
                code.code.values.store(address, size + 8, code.argument(1, machine_type::i64));
                code.code.values.load_slot(first, slot, 0);
                code.code.values.load_slot(last, slot, size + 8);
                code.store_result(0, first);
                code.store_result(1, last);
            });

            EXPECT_EQ(code.run({bits, bits}, 2), (std::vector{get_bits_of(type), get_bits_of(type)})) << size;
        }
    }
}

TEST(value_operations, load_and_store_at_every_offset_of_a_slot) {
    //an offset does not have to be a multiple of the size, and the slot does not have to be aligned for the value
    for (const uint32_t alignment : std::vector<uint32_t>{1, 8, 16}) {
        for (const uint32_t offset : std::vector<uint32_t>{0, 1, 4, 8, 255, 257, 4095, 4096, 32'767, 32'768, 100'001}) {
            for (const auto type : all_types) {
                generated_code code([type, alignment, offset](generated_code &code) {
                    //the first one also moves the place of the other one in the stack frame
                    const auto other_slot = code.code.functions.create_slot(3, 1);
                    const auto slot = code.code.functions.create_slot(offset + 8, alignment);
                    const auto address = code.create(machine_type::i64);
                    const auto value = code.create(type);
                    const auto from_slot = code.create(type);
                    const auto from_address = code.create(type);
                    code.code.values.store_slot(other_slot, 2, code.argument(1, machine_type::i8));
                    code.code.values.load(value, code.arguments, 0);
                    code.code.values.store_slot(slot, offset, value);
                    code.code.values.load_slot(from_slot, slot, offset);
                    code.code.values.slot_address(address, slot);
                    code.code.values.load(from_address, address, offset);
                    code.store_result(0, from_slot);
                    code.store_result(1, from_address);
                });

                EXPECT_EQ(code.run({bits, 5}, 2), (std::vector{get_bits_of(type), get_bits_of(type)})) << alignment << ", " << offset;
            }
        }
    }
}

TEST(value_operations, alignment_of_slots) {
    for (const uint32_t alignment : std::vector<uint32_t>{1, 2, 4, 8, 16}) {
        //the largest one makes a large stack frame
        for (const uint32_t size : std::vector<uint32_t>{1, 16, 24, 100'001}) {
            generated_code code([alignment, size](generated_code &code) {
                //without the right alignment, these move the other ones to an odd place
                const auto other_slot = code.code.functions.create_slot(3, 1);
                const auto first = code.code.functions.create_slot(size, alignment);
                const auto last_slot = code.code.functions.create_slot(1, 1);
                const auto second = code.code.functions.create_slot(size, alignment);

                for (const auto slot : {other_slot, last_slot}) {
                    code.code.values.store_slot(slot, 0, code.argument(0, machine_type::i8));
                }

                for (const auto &[index, slot] : {std::pair{0, first}, std::pair{1, second}}) {
                    const auto address = code.create(machine_type::i64);
                    code.code.values.slot_address(address, slot);
                    code.store_result(index, address);
                }
            });

            for (const auto address : code.run({5}, 2)) {
                EXPECT_EQ(address % alignment, 0) << alignment << ", " << size;
            }
        }
    }
}

TEST(value_operations, element_address) {
    for (const uint64_t size : std::vector<uint64_t>{0, 1, 8, 12, 0x1'0000'0001}) {
        generated_code code([size](generated_code &code) {
            const auto result = code.create(machine_type::i64);
            code.code.values.element_address(result, code.argument(0, machine_type::i64), code.argument(1, machine_type::i64), size);
            code.store_result(0, result);
        });

        EXPECT_EQ(code.run({1000, 7}), std::vector{1000 + 7 * size});
    }
}

TEST(value_operations, code_address) {
    shade::execution_state execution;
    shade::machine_code code(execution);
    const auto target = code.functions.create_function({.parameters = {machine_type::i64}});
    const auto caller = code.functions.create_function({.parameters = {machine_type::i64}});

    //the function is called before its code is added
    const auto parameters = code.functions.begin_function(caller);
    const auto address = code.values.create_register(machine_type::i64);
    code.values.code_address(address, target);
    code.functions.call_address(address, target.signature, parameters, {});
    code.functions.return_values({});
    code.functions.end_function();

    const auto memory = code.functions.begin_function(target);
    const auto value = code.values.create_register(machine_type::i64);
    code.values.constant(value, 42);
    code.values.store(memory[0], 0, value);
    code.functions.return_values({});
    code.functions.end_function();

    const auto executable = code.finish();
    uint64_t result = 0;
    executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(&result), 0, 0);

    EXPECT_EQ(result, 42);
}
