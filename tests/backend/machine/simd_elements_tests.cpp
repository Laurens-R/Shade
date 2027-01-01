//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/machine_constant.hpp>
#include <compiler/backend/targets/native/machine/shuffle_pattern.hpp>
#include <compiler/backend/targets/native/machine/vector_constants.hpp>

#include "generated_code.hpp"
#include "simd_values.hpp"

using shade::machine_register;
using shade::machine_type;
using shade::shuffle_kind;
using shade::shuffle_pattern;
using shade::simd_element;

namespace {
    constexpr simd_element all_elements[] = {simd_element::i8, simd_element::i16, simd_element::i32, simd_element::i64, simd_element::f32, simd_element::f64};

    /// A list of positions, and what it does.
    struct shuffle_case {
        std::string name;
        std::vector<uint8_t> positions;
    };

    /// The positions for two values with this number of elements.
    std::vector<shuffle_case> get_shuffle_cases(const size_t count) {
        std::vector<shuffle_case> cases;
        const auto add = [&](const std::string &name, const auto &get_position) {
            std::vector<uint8_t> positions;

            for (size_t index = 0; index < count; index++) {
                positions.push_back(static_cast<uint8_t>(get_position(index) % (count * 2)));
            }

            cases.push_back({name, positions});
        };

        for (size_t position = 0; position < count * 2; position++) {
            add(std::format("only {}", position), [&](const size_t) { return position; });
            add(std::format("from {}", position), [&](const size_t index) { return position + index; });
        }

        for (const size_t first : {size_t{0}, count}) {
            add(std::format("lower in turn, from {}", first), [&](const size_t index) { return first + index / 2 + index % 2 * count; });
            add(std::format("upper in turn, from {}", first), [&](const size_t index) { return first + count / 2 + index / 2 + index % 2 * count; });
            add(std::format("each twice, from {}", first), [&](const size_t index) { return first + index / 2; });
            add(std::format("reversed, from {}", first), [&](const size_t index) { return first + count - 1 - index; });
            add(std::format("swapped halves, from {}", first), [&](const size_t index) { return first + (index + count / 2) % count; });
        }

        add("even", [](const size_t index) { return index * 2; });
        add("odd", [](const size_t index) { return index * 2 + 1; });
        add("one of the other value", [&](const size_t index) { return index == count - 1 ? count : index; });

        std::mt19937 random(12'345);

        for (size_t number = 0; number < 12; number++) {
            add(std::format("random {}", number), [&](const size_t) { return random(); });
            add(std::format("random in one value {}", number), [&](const size_t) { return random() % count; });
        }

        return cases;
    }

    std::vector<uint8_t> get_bytes(const std::vector<uint64_t> &words) {
        std::vector<uint8_t> bytes(words.size() * sizeof(uint64_t));
        std::memcpy(bytes.data(), words.data(), bytes.size());

        return bytes;
    }

    /// The bytes of the elements at the positions.
    std::vector<uint8_t> collect(const std::vector<uint8_t> &bytes, const std::vector<uint8_t> &positions, const size_t element_size) {
        std::vector<uint8_t> result;

        for (const size_t position : positions) {
            result.insert(result.end(), bytes.begin() + static_cast<ptrdiff_t>(position * element_size), bytes.begin() + static_cast<ptrdiff_t>((position + 1) * element_size));
        }

        return result;
    }
}

TEST(simd_elements, constant) {
    for (const auto simd_type : simd_types) {
        const size_t size = shade::get_bit_count(simd_type) / 8;
        auto zeros_and_one = std::vector<uint8_t>(size);
        zeros_and_one.back() = 1;
        auto ones_and_zero = std::vector<uint8_t>(size, 0xFF);
        ones_and_zero.front() = 0xFE;
        auto equal_halves = get_bytes(get_words(2));
        equal_halves.append_range(get_bytes(get_words(2)));
        equal_halves.resize(size);

        for (const auto &bytes : {get_bytes(get_words(size / 8)), std::vector<uint8_t>(size), std::vector<uint8_t>(size, 0xFF), zeros_and_one, ones_and_zero, equal_halves}) {
            generated_code code([&](const generated_code &generated) {
                const auto result = generated.create(simd_type);
                generated.code.simd.constant(result, bytes);
                generated.store_result(0, result);
            }, true);

            EXPECT_EQ(get_bytes(code.run({}, size / 8)), bytes);
        }
    }
}

TEST(simd_elements, constants_are_stored_once) {
    shade::vector_constants constants;
    const auto bytes = get_bytes(get_words(4));
    auto doubled = get_bytes(get_words(2));
    const auto address = constants.get_address(bytes);
    const auto short_address = constants.get_address(doubled);
    doubled.append_range(get_bytes(get_words(2)));

    EXPECT_EQ(constants.get_address(bytes), address);
    EXPECT_EQ(constants.get_address(doubled), short_address);
    EXPECT_NE(address, short_address);
    EXPECT_EQ(std::memcmp(reinterpret_cast<const void *>(address), bytes.data(), bytes.size()), 0);

    for (size_t index = 1; index < 1000; index++) {
        (void) constants.get_address(get_bytes(get_words(4, index)));
    }

    EXPECT_EQ(constants.get_address(bytes), address);
    EXPECT_EQ(std::memcmp(reinterpret_cast<const void *>(address), bytes.data(), bytes.size()), 0);
}

TEST(simd_elements, splat_a_constant) {
    for (const auto element : all_elements) {
        const size_t element_size = shade::get_bit_count(element) / 8;

        for (const auto simd_type : simd_types) {
            //only the lowest bits count
            constexpr uint64_t bits = 0x8182'8384'8586'8788;
            generated_code code([&](const generated_code &generated) {
                const auto result = generated.create(simd_type);
                generated.code.simd.splat(element, result, shade::machine_constant{bits});
                generated.store_result(0, result);
            }, true);

            const size_t count = shade::get_bit_count(simd_type) / 8 / element_size;
            EXPECT_EQ(get_bytes(code.run({}, get_word_count(simd_type))), collect(get_bytes({bits}), std::vector<uint8_t>(count), element_size));
        }
    }
}

TEST(simd_elements, extract_and_insert) {
    const auto expect_all = [](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        constexpr auto element = get_simd_element<type>();

        for (const auto simd_type : simd_types) {
            const size_t word_count = get_word_count(simd_type);

            for (uint32_t index = 0; index < get_element_count<type>(simd_type); index++) {
                generated_code code([&](const generated_code &generated) {
                    const auto value = generated.argument(0, simd_type);
                    const auto number = generated.argument(word_count, get_machine_type<type>());
                    const auto result = generated.create(simd_type);
                    const auto extracted = generated.create(get_machine_type<type>());
                    generated.code.simd.extract(element, extracted, value, index);
                    generated.store_result(0, extracted);
                    generated.code.simd.insert(element, result, value, index, number);
                    generated.store_result(1, result);
                    generated.store_result(1 + word_count, value);
                    generated.code.simd.insert(element, value, value, index, number);
                    generated.store_result(1 + word_count * 2, value);
                }, true);

                const auto words = get_words(word_count);
                const auto elements = get_elements<type>(words, simd_type);
                auto changed = elements;
                changed[index] = static_cast<type>(42);
                auto arguments = words;
                arguments.push_back(to_argument(static_cast<type>(42)));
                const auto results = code.run(arguments, 1 + word_count * 3);
                const auto name = std::format("{} bytes, index {}", sizeof(type), index);
                expect_same_elements<type>({from_result<type>(results[0])}, {elements[index]}, name);
                expect_same_elements(get_elements<type>(results, simd_type, 1), changed, name);
                expect_same_elements(get_elements<type>(results, simd_type, 1 + word_count), elements, name);
                expect_same_elements(get_elements<type>(results, simd_type, 1 + word_count * 2), changed, name);
            }
        }
    };

    expect_all(uint8_t{});
    expect_all(uint16_t{});
    expect_all(uint32_t{});
    expect_all(uint64_t{});
    expect_all(float{});
    expect_all(double{});
}

TEST(simd_elements, shuffle) {
    for (const auto element : all_elements) {
        const size_t element_size = shade::get_bit_count(element) / 8;

        for (const auto simd_type : simd_types) {
            const size_t word_count = get_word_count(simd_type);
            const size_t count = word_count * sizeof(uint64_t) / element_size;

            for (const auto &[name, positions] : get_shuffle_cases(count)) {
                generated_code code([&](const generated_code &generated) {
                    const auto &simd = generated.code.simd;
                    const auto left = generated.argument(0, simd_type);
                    const auto right = generated.argument(word_count, simd_type);
                    const auto result = generated.create(simd_type);
                    simd.shuffle(element, result, left, right, positions);
                    generated.store_result(0, result);

                    const auto changed_left = generated.argument(0, simd_type);
                    simd.shuffle(element, changed_left, changed_left, right, positions);
                    generated.store_result(word_count, changed_left);

                    const auto changed_right = generated.argument(word_count, simd_type);
                    simd.shuffle(element, changed_right, left, changed_right, positions);
                    generated.store_result(word_count * 2, changed_right);

                    generated.store_result(word_count * 3, left);
                    generated.store_result(word_count * 4, right);
                    simd.shuffle(element, left, left, left, positions);
                    generated.store_result(word_count * 5, left);
                }, true);

                const auto arguments = get_words(word_count * 2);
                const auto bytes = get_bytes(arguments);
                auto one_value = get_bytes(get_words(word_count));
                one_value.append_range(get_bytes(get_words(word_count)));
                const auto shuffled = collect(bytes, positions, element_size);
                auto expected = shuffled;
                expected.append_range(shuffled);
                expected.append_range(shuffled);
                expected.append_range(bytes);
                expected.append_range(collect(one_value, positions, element_size));
                EXPECT_EQ(get_bytes(code.run(arguments, word_count * 6)), expected) << std::format("{}, {} elements of {} bytes", name, count, element_size);
            }
        }
    }
}

TEST(simd_elements, shuffle_with_more_values_than_registers) {
    constexpr size_t value_count = 40;

    for (const auto simd_type : simd_types) {
        const size_t word_count = get_word_count(simd_type);
        const size_t count = word_count * sizeof(uint64_t) / 2;
        const auto cases = get_shuffle_cases(count);
        generated_code code([&](const generated_code &generated) {
            std::vector<machine_register> values;

            for (size_t index = 0; index < value_count; index++) {
                values.push_back(generated.argument(index * word_count, simd_type));
            }

            //each result replaces a value, which a later shuffle uses
            for (size_t index = 0; index < cases.size(); index++) {
                generated.code.simd.shuffle(simd_element::i16, values[index * 7 % value_count], values[index % value_count], values[(index * 3 + 1) % value_count], cases[index].positions);
            }

            for (size_t index = 0; index < value_count; index++) {
                generated.store_result(index * word_count, values[index]);
            }
        }, true);

        const auto arguments = get_words(value_count * word_count);
        std::vector<std::vector<uint8_t>> expected;

        for (size_t index = 0; index < value_count; index++) {
            expected.push_back(get_bytes(get_words(word_count, index * word_count)));
        }

        for (size_t index = 0; index < cases.size(); index++) {
            auto bytes = expected[index % value_count];
            bytes.append_range(expected[(index * 3 + 1) % value_count]);
            expected[index * 7 % value_count] = collect(bytes, cases[index].positions, 2);
        }

        std::vector<uint8_t> expected_bytes;

        for (const auto &value : expected) {
            expected_bytes.append_range(value);
        }

        EXPECT_EQ(get_bytes(code.run(arguments, arguments.size())), expected_bytes);
    }
}

TEST(simd_elements, shuffle_patterns) {
    constexpr machine_register left{1, machine_type::simd128};
    constexpr machine_register right{2, machine_type::simd128};

    //the kind, and whether the values are swapped
    const auto expect_pattern = [&](const std::vector<uint8_t> &positions, const shuffle_kind kind, const bool is_swapped, const bool is_one_register = false) {
        const shuffle_pattern pattern(simd_element::i32, left, is_one_register ? left : right, positions);
        EXPECT_EQ(pattern.kind, kind) << testing::PrintToString(positions);
        EXPECT_EQ(pattern.first, is_swapped ? right : left) << testing::PrintToString(positions);
    };

    expect_pattern({0, 1, 2, 3}, shuffle_kind::copy, false);
    expect_pattern({4, 5, 6, 7}, shuffle_kind::copy, true);
    expect_pattern({2, 2, 2, 2}, shuffle_kind::one_element, false);
    expect_pattern({4, 4, 4, 4}, shuffle_kind::one_element, true);
    expect_pattern({0, 4, 1, 5}, shuffle_kind::interleave_lower, false);
    expect_pattern({4, 0, 5, 1}, shuffle_kind::interleave_lower, true);
    expect_pattern({2, 6, 3, 7}, shuffle_kind::interleave_upper, false);
    expect_pattern({6, 2, 7, 3}, shuffle_kind::interleave_upper, true);
    expect_pattern({3, 2, 1, 0}, shuffle_kind::one_value, false);
    expect_pattern({7, 6, 5, 4}, shuffle_kind::one_value, true);
    expect_pattern({0, 1, 2, 4}, shuffle_kind::two_values, false);
    //both values are the same
    expect_pattern({4, 1, 6, 3}, shuffle_kind::copy, false, true);
    expect_pattern({0, 4, 1, 5}, shuffle_kind::one_value, false, true);

    const std::vector<uint8_t> positions = {1, 6, 0, 3};
    const shuffle_pattern pattern(simd_element::i32, left, right, positions);
    EXPECT_EQ(pattern.get_positions(4), positions);
    EXPECT_EQ(pattern.get_positions(2), (std::vector<uint8_t>{2, 3, 12, 13, 0, 1, 6, 7}));
}
