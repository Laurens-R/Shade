//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_VALUES_HPP
#define SHADE_SIMD_VALUES_HPP

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/machine_register.hpp>
#include <compiler/backend/targets/native/machine/machine_type.hpp>
#include <compiler/backend/targets/native/machine/simd_element.hpp>
#include <compiler/backend/targets/native/machine/simd_operations.hpp>

#include "generated_code.hpp"

inline constexpr shade::machine_type simd_types[] = {shade::machine_type::simd128, shade::machine_type::simd256};

constexpr size_t get_word_count(const shade::machine_type type) {
    return shade::get_bit_count(type) <= 64 ? 1 : shade::get_bit_count(type) / 64;
}

/// Different bits in every byte of every value.
constexpr uint64_t get_word(const size_t index) {
    return 0x0102'0304'0506'0708 * (index % 31 + 1) + index * 0x9E37'79B9'7F4A'7C15;
}

inline std::vector<uint64_t> get_words(const size_t count, const size_t first = 0) {
    std::vector<uint64_t> words;

    for (size_t index = 0; index < count; index++) {
        words.push_back(get_word(first + index));
    }

    return words;
}

/// The elements of a type of C++.
template <typename type>
constexpr shade::simd_element get_simd_element() {
    if constexpr (std::is_same_v<type, float>) {
        return shade::simd_element::f32;
    } else if constexpr (std::is_same_v<type, double>) {
        return shade::simd_element::f64;
    } else if constexpr (sizeof(type) == 1) {
        return shade::simd_element::i8;
    } else if constexpr (sizeof(type) == 2) {
        return shade::simd_element::i16;
    } else if constexpr (sizeof(type) == 4) {
        return shade::simd_element::i32;
    } else {
        return shade::simd_element::i64;
    }
}

template <typename type>
constexpr size_t get_element_count(const shade::machine_type simd_type) {
    return shade::get_bit_count(simd_type) / 8 / sizeof(type);
}

/// The elements of the SIMD value that starts at the word.
template <typename type>
std::vector<type> get_elements(const std::vector<uint64_t> &words, const shade::machine_type simd_type, const size_t first_word = 0) {
    std::vector<type> elements(get_element_count<type>(simd_type));
    std::memcpy(elements.data(), words.data() + first_word, elements.size() * sizeof(type));

    return elements;
}

/// The words of a list of elements. A last word that is not full gets zeros.
template <typename type>
std::vector<uint64_t> to_words(const std::vector<type> &elements) {
    std::vector<uint64_t> words((elements.size() * sizeof(type) + sizeof(uint64_t) - 1) / sizeof(uint64_t));
    std::memcpy(words.data(), elements.data(), elements.size() * sizeof(type));

    return words;
}

/// Only the bits of a NaN can differ.
template <typename type>
bool is_same(const type left, const type right) {
    if constexpr (std::is_floating_point_v<type>) {
        if (std::isnan(left) || std::isnan(right)) {
            return std::isnan(left) && std::isnan(right);
        }
    }

    return std::memcmp(&left, &right, sizeof(type)) == 0;
}

template <typename type>
void expect_same_elements(const std::vector<type> &left, const std::vector<type> &right, const std::string &name) {
    ASSERT_EQ(left.size(), right.size()) << name;

    for (size_t index = 0; index < left.size(); index++) {
        EXPECT_TRUE(is_same(left[index], right[index])) << std::format("{}, element {}: {} instead of {}", name, index, left[index], right[index]);
    }
}

template <typename type>
std::vector<type> get_integers() {
    using limits = std::numeric_limits<type>;
    using unsigned_type = std::make_unsigned_t<type>;
    const auto middle = static_cast<unsigned_type>(std::numeric_limits<unsigned_type>::max() / 2);

    return {0, 1, 2, 7, 100, static_cast<type>(middle - 1), static_cast<type>(middle), static_cast<type>(middle + 1), static_cast<type>(middle + 2), static_cast<type>(-100), static_cast<type>(-2), static_cast<type>(-1), limits::max(), limits::min()};
}

template <typename type>
std::vector<type> get_numbers() {
    using limits = std::numeric_limits<type>;
    std::vector<type> numbers = {0, 1, 3, limits::max(), limits::min(), limits::denorm_min(), limits::infinity(), limits::quiet_NaN()};

    //halfway between two integers, and close to it
    for (const double number : {0.1, 0.5, 1.5, 2.5, 3.5, 0.49999997, 0.50000006, 0.99, 8388607.5, 4503599627370495.5}) {
        numbers.push_back(static_cast<type>(number));
    }

    for (const double number : {100.0, 0x1p23, 0x1p31, 0x1p32, 0x1p52, 0x1p63}) {
        numbers.push_back(static_cast<type>(number));
        numbers.push_back(std::nextafter(static_cast<type>(number), type{0}));
        numbers.push_back(std::nextafter(static_cast<type>(number), limits::infinity()));
    }

    const size_t count = numbers.size();

    for (size_t index = 0; index < count; index++) {
        numbers.push_back(-numbers[index]);
    }

    return numbers;
}

template <typename type>
std::vector<type> get_values() {
    if constexpr (std::is_floating_point_v<type>) {
        return get_numbers<type>();
    } else {
        return get_integers<type>();
    }
}

/// Adds an operation with two operands to the code. One with a single operand ignores the last register.
using simd_operation = std::function<void(const shade::simd_operations &simd, shade::machine_register result, shade::machine_register left, shade::machine_register right)>;

/// Compares an operation with a calculation for each element. Each combination of two values is at some place in the operands, and the result is also one of the operands, or both.
template <typename type, typename result_type = type>
void expect_operation(const std::string &name, const simd_operation &add_operation, const auto &calculate) {
    static_assert(sizeof(type) == sizeof(result_type));
    const auto values = get_values<type>();

    for (const auto simd_type : simd_types) {
        const size_t word_count = get_word_count(simd_type);
        const size_t element_count = get_element_count<type>(simd_type);
        generated_code code([&](const generated_code &generated) {
            const auto &simd = generated.code.simd;
            const auto left = generated.argument(0, simd_type);
            const auto right = generated.argument(word_count, simd_type);
            const auto result = generated.create(simd_type);
            add_operation(simd, result, left, right);
            generated.store_result(0, result);

            const auto changed_left = generated.argument(0, simd_type);
            add_operation(simd, changed_left, changed_left, right);
            generated.store_result(word_count, changed_left);

            const auto changed_right = generated.argument(word_count, simd_type);
            add_operation(simd, changed_right, left, changed_right);
            generated.store_result(word_count * 2, changed_right);

            add_operation(simd, left, left, left);
            generated.store_result(word_count * 3, left);
            //an operation does not change its operands
            generated.store_result(word_count * 4, right);
        }, true);

        for (size_t start = 0; start < values.size() * values.size(); start += element_count) {
            std::vector<type> left;
            std::vector<type> right;
            std::vector<result_type> expected;
            std::vector<result_type> expected_for_equal;

            for (size_t index = start; index < start + element_count; index++) {
                left.push_back(values[index / values.size() % values.size()]);
                right.push_back(values[index % values.size()]);
                expected.push_back(static_cast<result_type>(calculate(left.back(), right.back())));
                expected_for_equal.push_back(static_cast<result_type>(calculate(left.back(), left.back())));
            }

            auto arguments = to_words(left);
            arguments.append_range(to_words(right));
            const auto results = code.run(arguments, word_count * 5);
            const auto full_name = std::format("{}, {} bits, start {}", name, shade::get_bit_count(simd_type), start);

            expect_same_elements(get_elements<result_type>(results, simd_type), expected, full_name);
            expect_same_elements(get_elements<result_type>(results, simd_type, word_count), expected, full_name + ", result is left");
            expect_same_elements(get_elements<result_type>(results, simd_type, word_count * 2), expected, full_name + ", result is right");
            expect_same_elements(get_elements<result_type>(results, simd_type, word_count * 3), expected_for_equal, full_name + ", all equal");
            expect_same_elements(get_elements<type>(results, simd_type, word_count * 4), right, full_name + ", operand");

            if (testing::Test::HasFailure()) {
                return;
            }
        }
    }
}

#endif //SHADE_SIMD_VALUES_HPP
