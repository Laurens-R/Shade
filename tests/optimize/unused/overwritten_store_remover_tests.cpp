//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/instruction_effects.hpp>
#include <compiler/frontend/optimize/unused/overwritten_store_remover.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::register_number;

namespace {
    using code_adder = std::function<void(built_function &)>;

    /// The operands of each write in the function. Every instruction has operands of its own, so they also tell two equal writes apart.
    std::vector<uint32_t> find_writes(const shade::bytecode_function &function) {
        std::vector<uint32_t> writes;

        for (const auto &block : function.blocks) {
            for (const auto &instruction : block.instructions) {
                if (shade::get_effect(instruction) == shade::instruction_effect::writes_memory) {
                    writes.push_back(instruction.first_operand);
                }
            }
        }

        return writes;
    }

    /// Which writes are removed, such as 0 for the first one. The code is in a function with two addresses and an `i64` as its parameters. Nothing else may be removed.
    std::vector<size_t> find_removed_writes(const code_adder &add_code) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}});
        test.set_position();
        add_code(test);
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "");

        const auto count_instructions = [&] {
            size_t count = 0;

            for (const auto &block : test.function().blocks) {
                count += block.instructions.size();
            }

            return count;
        };

        const auto writes = find_writes(test.function());
        const size_t instruction_count = count_instructions();
        shade::overwritten_store_remover::run(test.function());
        EXPECT_EQ(test.find_error(), "");

        const auto remaining = find_writes(test.function());
        std::vector<size_t> removed;

        for (size_t index = 0, place = 0; index < writes.size(); ++index) {
            if (place < remaining.size() && remaining[place] == writes[index]) {
                ++place;
            } else {
                removed.push_back(index);
            }
        }

        EXPECT_EQ(instruction_count - count_instructions(), removed.size());

        return removed;
    }

    const std::vector<size_t> nothing = {};
    const std::vector<size_t> first_write = {0};

    /// Writes 8 bytes at the first parameter twice, with something in between.
    std::vector<size_t> find_removed_writes_around(const code_adder &add_code) {
        return find_removed_writes([&](built_function &test) {
            test.builder.memory.store(test.parameter(0), test.parameter(2));
            add_code(test);
            test.builder.memory.store(test.parameter(0), test.parameter(2));
        });
    }

    register_number create_size(built_function &test, const uint64_t size) {
        return test.builder.constants.integer(bytecode_type::i64, size);
    }

    register_number create_distance(built_function &test, const uint64_t distance) {
        return test.builder.constants.offset_address(test.parameter(0), distance);
    }

    register_number create_slot(built_function &test) {
        return test.builder.constants.slot_address(test.builder.add_slot(64, 8));
    }

    register_number create_element(built_function &test) {
        return test.builder.constants.element_address(test.parameter(0), test.parameter(2), 16);
    }

    void clear(built_function &test, const register_number address, const uint64_t size) {
        test.builder.memory.clear_memory(address, create_size(test, size));
    }

    void copy(built_function &test, const register_number target, const register_number source, const uint64_t size) {
        test.builder.memory.copy_memory(target, source, create_size(test, size));
    }

    /// The constructor in /docs/compiler/optimizer.md#stores-that-are-overwritten, which first writes a 0 to each field and then another value.
    void expect_one_store_for_each_field(const uint64_t second_value, const std::string_view text) {
        built_function test({.parameters = {bytecode_type::address}});
        auto &builder = test.builder;
        const auto zero = builder.constants.integer(bytecode_type::i8, 0);
        const auto second = second_value == 0 ? zero : builder.constants.integer(bytecode_type::i8, second_value);
        const std::array fields = {test.parameter(0), create_distance(test, 1), create_distance(test, 2), create_distance(test, 3)};

        for (const auto value : {zero, second}) {
            for (const auto field : fields) {
                builder.memory.store(field, value);
            }
        }

        builder.block_ends.return_values();
        expect_optimized(test.program, shade::overwritten_store_remover::run, text);
    }
}

TEST(overwritten_store_remover, constructor_with_equal_values) {
    expect_one_store_for_each_field(0, R"(

  block 0 (%0: address):
    %1 = constant i8 0
    %2 = offset_address %0, 1
    %3 = offset_address %0, 2
    %4 = offset_address %0, 3
    store i8 %0, 0, %1
    store i8 %2, 0, %1
    store i8 %3, 0, %1
    store i8 %4, 0, %1
    return
)");
}

TEST(overwritten_store_remover, constructor_with_other_values) {
    expect_one_store_for_each_field(7, R"(

  block 0 (%0: address):
    %1 = constant i8 0
    %2 = constant i8 7
    %3 = offset_address %0, 1
    %4 = offset_address %0, 2
    %5 = offset_address %0, 3
    store i8 %0, 0, %2
    store i8 %3, 0, %2
    store i8 %4, 0, %2
    store i8 %5, 0, %2
    return
)");
}

TEST(overwritten_store_remover, field_that_is_written_three_times) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.store(test.parameter(0), test.parameter(2)); }), (std::vector<size_t>{0, 1}));
}

TEST(overwritten_store_remover, each_combination_of_writes) {
    const std::array<code_adder, 3> writes = {
        [](built_function &test) { test.builder.memory.store(create_distance(test, 8), test.parameter(2)); },
        [](built_function &test) { clear(test, create_distance(test, 8), 8); },
        [](built_function &test) { copy(test, create_distance(test, 8), create_distance(test, 100), 8); }
    };

    for (size_t first = 0; first < writes.size(); ++first) {
        for (size_t second = 0; second < writes.size(); ++second) {
            SCOPED_TRACE(testing::Message() << first << " and then " << second);

            EXPECT_EQ(find_removed_writes([&](built_function &test) {
                writes[first](test);
                writes[second](test);
            }), first_write);
        }
    }
}

//the distance of an address and that of a `store` are added
TEST(overwritten_store_remover, same_place_through_another_distance) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(create_distance(test, 8), test.parameter(2), 4);
        test.builder.memory.store(test.parameter(0), test.parameter(2), 12);
    }), first_write);
}

TEST(overwritten_store_remover, clear_memory_that_several_stores_overwrite) {
    const auto find_removed = [](const std::vector<uint64_t> &offsets) {
        return find_removed_writes([&](built_function &test) {
            clear(test, test.parameter(0), 32);

            for (const auto offset : offsets) {
                test.builder.memory.store(test.parameter(0), test.parameter(2), offset);
            }
        });
    };

    EXPECT_EQ(find_removed({0, 8, 16, 24}), first_write);
    //the last one joins the ranges on both sides
    EXPECT_EQ(find_removed({16, 0, 24, 8}), first_write);
    EXPECT_EQ(find_removed({8, 24, 16, 0}), first_write);
    //ranges that overlap
    EXPECT_EQ(find_removed({0, 6, 12, 18, 24}), first_write);

    //bytes between the fields, at the start and at the end
    EXPECT_EQ(find_removed({0, 8, 24}), nothing);
    EXPECT_EQ(find_removed({0, 8, 17, 24}), nothing);
    EXPECT_EQ(find_removed({8, 16, 24}), nothing);
    EXPECT_EQ(find_removed({0, 8, 16}), nothing);
}

TEST(overwritten_store_remover, bytes_in_front_of_the_start) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2), uint64_t{0} - 8);
        test.builder.memory.store(test.parameter(0), test.parameter(2));
        test.builder.memory.store(test.parameter(0), test.parameter(2), 8);
        clear(test, create_distance(test, uint64_t{0} - 8), 16);
    }), (std::vector<size_t>{0, 1}));
}

TEST(overwritten_store_remover, element_with_an_unknown_index) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        const auto element = create_element(test);
        test.builder.memory.store(element, test.parameter(2));
        test.builder.memory.store(test.builder.constants.offset_address(element, 8), test.parameter(2));
        clear(test, element, 16);
    }), (std::vector<size_t>{0, 1}));

    //two registers can have another index
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(create_element(test), test.parameter(2));
        test.builder.memory.store(create_element(test), test.parameter(2));
    }), nothing);

    //a `load` of another element can read this one
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i8, create_element(test)); }), nothing);
}

TEST(overwritten_store_remover, load_of_other_bytes) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i64, test.parameter(0), 8); }), first_write);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i64, test.parameter(0), uint64_t{0} - 8); }), first_write);

    //what is left of a range on both sides can still be used
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        for (const uint64_t offset : {0, 8, 16}) {
            test.builder.memory.store(test.parameter(0), test.parameter(2), offset);
        }

        test.builder.memory.load(bytecode_type::i64, test.parameter(0), 8);
        clear(test, test.parameter(0), 24);
    }), (std::vector<size_t>{0, 2}));
}

TEST(overwritten_store_remover, load_of_the_same_bytes) {
    for (const uint64_t offset : {0, 7}) {
        EXPECT_EQ(find_removed_writes_around([&](built_function &test) { test.builder.memory.load(bytecode_type::i8, test.parameter(0), offset); }), nothing);
    }

    //it starts in front of the written bytes
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i64, test.parameter(0), uint64_t{0} - 7); }), nothing);
}

TEST(overwritten_store_remover, load_through_another_address) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i8, test.parameter(1), 100); }), nothing);
    //the parameter can be the address of a slot
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i8, create_slot(test)); }), nothing);

    const auto find_removed_in_slot = [](const std::function<register_number(built_function &, shade::slot_number)> &create_address) {
        return find_removed_writes([&](built_function &test) {
            const auto slot = test.builder.add_slot(64, 8);
            const auto address = test.builder.constants.slot_address(slot);
            test.builder.memory.store(address, test.parameter(2));
            test.builder.memory.load(bytecode_type::i64, create_address(test, slot));
            test.builder.memory.store(address, test.parameter(2));
        });
    };

    EXPECT_EQ(find_removed_in_slot([](built_function &test, shade::slot_number) { return create_slot(test); }), first_write);
    EXPECT_EQ(find_removed_in_slot([](built_function &test, shade::slot_number) { return test.builder.constants.element_address(create_slot(test), test.parameter(2), 8); }), first_write);
    EXPECT_EQ(find_removed_in_slot([](built_function &test, const shade::slot_number slot) { return test.builder.constants.slot_address(slot); }), nothing);
}

TEST(overwritten_store_remover, source_of_a_copy) {
    const auto find_removed = [](const code_adder &add_first, const uint64_t target, const uint64_t source) {
        return find_removed_writes([&](built_function &test) {
            add_first(test);
            copy(test, create_distance(test, target), create_distance(test, source), 8);
        });
    };

    const code_adder store_8_bytes = [](built_function &test) { test.builder.memory.store(test.parameter(0), test.parameter(2)); };
    const code_adder store_4_bytes = [](built_function &test) { test.builder.memory.store(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 1)); };

    //the last 4 bytes are read before they are written
    EXPECT_EQ(find_removed(store_8_bytes, 0, 4), nothing);
    EXPECT_EQ(find_removed(store_4_bytes, 0, 4), first_write);
    EXPECT_EQ(find_removed(store_8_bytes, 0, 8), first_write);
    EXPECT_EQ(find_removed(store_4_bytes, 0, uint64_t{0} - 4), nothing);
    EXPECT_EQ(find_removed(store_8_bytes, 0, 0), nothing);

    //through another address, which can be the same one
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { copy(test, test.parameter(1), test.parameter(1), 8); }), nothing);
}

//a copy that is removed does not read its source anymore
TEST(overwritten_store_remover, source_of_a_removed_copy) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(1), test.parameter(2));
        copy(test, test.parameter(0), test.parameter(1), 8);
        test.builder.memory.store(test.parameter(1), test.parameter(2));
        clear(test, test.parameter(0), 8);
    }), (std::vector<size_t>{0, 1}));
}

TEST(overwritten_store_remover, size_that_is_not_constant) {
    //as the second write
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2));
        test.builder.memory.clear_memory(test.parameter(0), test.parameter(2));
    }), nothing);
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2));
        test.builder.memory.copy_memory(test.parameter(0), create_slot(test), test.parameter(2));
    }), nothing);

    //as the first write
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.clear_memory(test.parameter(0), test.parameter(2));
        test.builder.memory.copy_memory(test.parameter(0), create_slot(test), test.parameter(2));
        clear(test, test.parameter(0), 1000);
    }), nothing);

    //between two writes, a target changes nothing and a source can be read completely
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.clear_memory(test.parameter(0), test.parameter(2)); }), first_write);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.copy_memory(create_slot(test), create_distance(test, 100), test.parameter(2)); }), nothing);
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        const auto slot = create_slot(test);
        test.builder.memory.store(slot, test.parameter(2));
        test.builder.memory.copy_memory(test.parameter(0), create_slot(test), test.parameter(2));
        test.builder.memory.store(slot, test.parameter(2));
    }), first_write);
}

//the end of such a place would be in front of its start
TEST(overwritten_store_remover, size_that_is_too_large) {
    for (const uint64_t size : {std::numeric_limits<uint64_t>::max(), uint64_t{1} << 63}) {
        EXPECT_EQ(find_removed_writes([&](built_function &test) {
            test.builder.memory.store(test.parameter(0), test.parameter(2));
            clear(test, test.parameter(0), size);
        }), nothing);
        EXPECT_EQ(find_removed_writes_around([&](built_function &test) { copy(test, create_slot(test), test.parameter(0), size); }), nothing);
    }

    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2), std::numeric_limits<int64_t>::max() - 4);
        test.builder.memory.store(test.parameter(0), test.parameter(2), std::numeric_limits<int64_t>::max() - 4);
    }), nothing);
}

TEST(overwritten_store_remover, size_of_0) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        clear(test, test.parameter(0), 0);
        copy(test, test.parameter(0), test.parameter(1), 0);
    }), (std::vector<size_t>{0, 1}));
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2));
        clear(test, test.parameter(0), 0);
    }), (std::vector<size_t>{1}));
}

TEST(overwritten_store_remover, second_write_that_is_smaller) {
    for (const uint64_t offset : {0, 4}) {
        EXPECT_EQ(find_removed_writes([&](built_function &test) {
            test.builder.memory.store(test.parameter(0), test.parameter(2));
            test.builder.memory.store(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 1), offset);
        }), nothing);
    }
}

//a value uses all of its 16 or 32 bytes
TEST(overwritten_store_remover, simd_values) {
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        for (const uint64_t offset : {0, 8, 16, 24, 32}) {
            test.builder.memory.store(test.parameter(0), test.parameter(2), offset);
        }

        test.builder.memory.store(test.parameter(0), test.builder.simd.splat(bytecode_type::i64x4, test.parameter(2)));
    }), (std::vector<size_t>{0, 1, 2, 3}));
    EXPECT_EQ(find_removed_writes([](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.builder.simd.splat(bytecode_type::i64x4, test.parameter(2)));
        test.builder.memory.store(test.parameter(0), test.builder.simd.splat(bytecode_type::i64x2, test.parameter(2)));
    }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::i8x16, test.parameter(0), uint64_t{0} - 15); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::f64x4, test.parameter(0), uint64_t{0} - 31); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.memory.load(bytecode_type::f64x4, test.parameter(0), uint64_t{0} - 32); }), first_write);
}

TEST(overwritten_store_remover, instruction_that_only_gives_a_result) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.integers.add(test.parameter(2), test.parameter(2)); }), first_write);
}

TEST(overwritten_store_remover, check_between_the_writes) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.checks.check_null(test.parameter(1)); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.checks.check_bounds(test.parameter(2), test.parameter(2)); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.checks.check_divisor(test.parameter(2)); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.checks.check(test.builder.constants.boolean(true), shade::runtime_error_kind{}); }), nothing);
}

TEST(overwritten_store_remover, call_between_the_writes) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1), test.parameter(2)}); }), nothing);
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.calls.call_runtime(shade::runtime_function::free_block, {test.parameter(1)}); }), nothing);
    //it only reads, but it can read these bytes
    EXPECT_EQ(find_removed_writes_around([](built_function &test) { test.builder.calls.call_runtime(shade::runtime_function::get_character, {test.parameter(1), test.parameter(2), test.parameter(2)}); }), nothing);
}

TEST(overwritten_store_remover, second_write_in_another_block) {
    EXPECT_EQ(find_removed_writes_around([](built_function &test) {
        const auto next = test.builder.add_block();
        test.builder.block_ends.jump(next);
        test.builder.set_block(next);
    }), nothing);
}

TEST(overwritten_store_remover, only_the_last_ranges_are_remembered) {
    for (const size_t count : {shade::limits::maximum_overwritten_ranges - 1, shade::limits::maximum_overwritten_ranges}) {
        const auto removed = find_removed_writes_around([&](built_function &test) {
            for (size_t index = 1; index <= count; ++index) {
                test.builder.memory.store(test.parameter(0), test.parameter(2), index * 16);
            }
        });

        EXPECT_EQ(removed, count < shade::limits::maximum_overwritten_ranges ? first_write : nothing);
    }
}

//a `load` in the middle of a range makes two of it
TEST(overwritten_store_remover, range_that_is_divided_counts_twice) {
    for (const size_t count : {shade::limits::maximum_overwritten_ranges - 1, shade::limits::maximum_overwritten_ranges}) {
        const auto removed = find_removed_writes_around([&](built_function &test) {
            test.builder.memory.load(bytecode_type::i64, test.parameter(0), 1008);
            clear(test, create_distance(test, 1000), 24);

            //the store at the end and the two parts are the others
            for (size_t index = 1; index <= count - 2; ++index) {
                test.builder.memory.store(test.parameter(0), test.parameter(2), index * 16);
            }
        });

        EXPECT_EQ(removed, count < shade::limits::maximum_overwritten_ranges ? first_write : nothing);
    }
}
