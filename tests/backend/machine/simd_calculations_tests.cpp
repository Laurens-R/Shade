//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/comparison_kind.hpp>
#include <compiler/backend/targets/native/machine/machine_constant.hpp>

#include "generated_code.hpp"
#include "simd_values.hpp"

using shade::float_comparison;
using shade::integer_comparison;
using shade::machine_constant;
using shade::machine_register;
using shade::machine_type;
using shade::simd_element;
using shade::simd_operations;

namespace {
    /// Calls the function with a value of each type.
    template <typename... types>
    void for_each_type(const auto &function) {
        (function(types{}), ...);
    }

    using binary_operation = void (simd_operations::*)(simd_element, machine_register, machine_register, machine_register) const;
    using unary_operation = void (simd_operations::*)(simd_element, machine_register, machine_register) const;

    template <typename type>
    void expect_binary(const std::string &name, const binary_operation operation, const auto &calculate) {
        expect_operation<type>(name, [&](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
            (simd.*operation)(get_simd_element<type>(), result, left, right);
        }, calculate);
    }

    template <typename type>
    void expect_unary(const std::string &name, const unary_operation operation, const auto &calculate) {
        expect_operation<type>(name, [&](const simd_operations &simd, const machine_register result, const machine_register value, const machine_register) {
            (simd.*operation)(get_simd_element<type>(), result, value);
        }, [&](const type value, const type) { return calculate(value); });
    }

    /// Calculates without a sign, because only that wraps around in C++.
    template <typename type>
    type wrap(const type left, const type right, const auto &calculate) {
        if constexpr (std::is_floating_point_v<type>) {
            return calculate(left, right);
        } else {
            return static_cast<type>(calculate(static_cast<uint64_t>(left), static_cast<uint64_t>(right)));
        }
    }

    template <typename type>
    type get_mask(const bool condition) {
        return condition ? static_cast<type>(~type{0}) : type{0};
    }

    template <typename type>
    void expect_integer_comparison(const std::string &name, const integer_comparison kind, const auto &compare) {
        expect_operation<type>(name, [&](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
            simd.compare(kind, get_simd_element<type>(), result, left, right);
        }, [&](const type left, const type right) { return get_mask<type>(compare(left, right)); });
    }

    template <typename type, typename mask_type>
    void expect_float_comparison(const std::string &name, const float_comparison kind, const auto &compare) {
        expect_operation<type, mask_type>(name, [&](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
            simd.compare(kind, get_simd_element<type>(), result, left, right);
        }, [&](const type left, const type right) { return get_mask<mask_type>(compare(left, right)); });
    }

    /// The operation that gets the number of positions in a register, and the one that gets a constant.
    using shift_by_register = void (simd_operations::*)(simd_element, machine_register, machine_register, machine_register) const;
    using shift_by_constant = void (simd_operations::*)(simd_element, machine_register, machine_register, machine_constant) const;

    template <typename type>
    void expect_shift(const std::string &name, const shift_by_register with_register, const shift_by_constant with_constant, const auto &calculate) {
        constexpr uint32_t bit_count = sizeof(type) * 8;

        for (const uint32_t positions : {0U, 1U, 7U, bit_count / 2, bit_count - 1, bit_count, bit_count + 3, 256U, 0xFFFF'FFFFU, 0x8000'0005U}) {
            const auto expected = [&](const type value, const type) { return static_cast<type>(calculate(value, positions % bit_count)); };

            expect_operation<type>(std::format("{} by a constant of {}", name, positions), [&](const simd_operations &simd, const machine_register result, const machine_register value, const machine_register) {
                (simd.*with_constant)(get_simd_element<type>(), result, value, machine_constant{positions});
            }, expected);

            for (const auto simd_type : simd_types) {
                const size_t word_count = get_word_count(simd_type);
                generated_code code([&](const generated_code &generated) {
                    const auto value = generated.argument(0, simd_type);
                    const auto count = generated.argument(word_count, machine_type::i32);
                    const auto result = generated.create(simd_type);
                    (generated.code.simd.*with_register)(get_simd_element<type>(), result, value, count);
                    generated.store_result(0, result);
                    (generated.code.simd.*with_register)(get_simd_element<type>(), value, value, count);
                    generated.store_result(word_count, value);
                    //still the same number
                    generated.store_result(word_count * 2, count);
                }, true);

                const auto values = get_integers<type>();

                for (size_t start = 0; start < values.size(); start++) {
                    std::vector<type> operands;
                    std::vector<type> results;

                    for (size_t index = 0; index < get_element_count<type>(simd_type); index++) {
                        operands.push_back(values[(start + index) % values.size()]);
                        results.push_back(expected(operands.back(), 0));
                    }

                    auto arguments = to_words(operands);
                    arguments.push_back(to_argument(positions));
                    const auto words = code.run(arguments, word_count * 2 + 1);
                    const auto full_name = std::format("{} by a register of {}", name, positions);
                    expect_same_elements(get_elements<type>(words, simd_type), results, full_name);
                    expect_same_elements(get_elements<type>(words, simd_type, word_count), results, full_name);
                    EXPECT_EQ(static_cast<uint32_t>(words.back()), positions);
                }
            }
        }
    }

    /// Adds neighbours until one value is left.
    template <typename type>
    type add_neighbours(std::vector<type> values) {
        while (values.size() > 1) {
            std::vector<type> sums;

            for (size_t index = 0; index < values.size(); index += 2) {
                sums.push_back(wrap(values[index], values[index + 1], std::plus()));
            }

            values = sums;
        }

        return values[0];
    }

    /// Any number to an integer of 32 bits: the nearest one, and the even one if it is halfway.
    template <typename type>
    type convert(const float number) {
        using limits = std::numeric_limits<type>;

        if (std::isnan(number)) {
            return 0;
        }

        const double rounded = std::nearbyint(static_cast<double>(number));

        if (rounded <= static_cast<double>(limits::min())) {
            return limits::min();
        }

        return rounded >= static_cast<double>(limits::max()) ? limits::max() : static_cast<type>(rounded);
    }
}

TEST(simd_calculations, add_subtract_and_multiply) {
    for_each_type<uint8_t, uint16_t, uint32_t, uint64_t, float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("add", &simd_operations::add, [](const type left, const type right) { return wrap(left, right, std::plus()); });
        expect_binary<type>("subtract", &simd_operations::subtract, [](const type left, const type right) { return wrap(left, right, std::minus()); });
    });

    for_each_type<uint16_t, uint32_t, float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("multiply", &simd_operations::multiply, [](const type left, const type right) { return wrap(left, right, std::multiplies()); });
    });
}

TEST(simd_calculations, divide_and_square_root) {
    for_each_type<float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("divide", &simd_operations::divide, [](const type left, const type right) { return left / right; });
        expect_unary<type>("square root", &simd_operations::square_root, [](const type value) { return std::sqrt(value); });
    });
}

TEST(simd_calculations, negate_and_absolute) {
    for_each_type<int8_t, int16_t, int32_t, int64_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_unary<type>("negate", &simd_operations::negate, [](const type value) { return wrap(type{0}, value, std::minus()); });
    });

    for_each_type<int8_t, int16_t, int32_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_unary<type>("absolute", &simd_operations::absolute, [](const type value) { return value < 0 ? wrap(type{0}, value, std::minus()) : value; });
    });

    for_each_type<float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_unary<type>("negate", &simd_operations::negate, [](const type value) { return -value; });
        expect_unary<type>("absolute", &simd_operations::absolute, [](const type value) { return std::abs(value); });
    });
}

TEST(simd_calculations, rounding) {
    for_each_type<float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_unary<type>("floor", &simd_operations::floor, [](const type value) { return std::floor(value); });
        expect_unary<type>("ceiling", &simd_operations::ceiling, [](const type value) { return std::ceil(value); });
        expect_unary<type>("truncate", &simd_operations::truncate, [](const type value) { return std::trunc(value); });
        expect_unary<type>("round", &simd_operations::round, [](const type value) { return std::nearbyint(value); });
    });
}

TEST(simd_calculations, min_and_max) {
    for_each_type<int8_t, int16_t, int32_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("min signed", &simd_operations::min_signed, [](const type left, const type right) { return left < right ? left : right; });
        expect_binary<type>("max signed", &simd_operations::max_signed, [](const type left, const type right) { return left > right ? left : right; });
    });

    for_each_type<uint8_t, uint16_t, uint32_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("min unsigned", &simd_operations::min_unsigned, [](const type left, const type right) { return left < right ? left : right; });
        expect_binary<type>("max unsigned", &simd_operations::max_unsigned, [](const type left, const type right) { return left > right ? left : right; });
    });

    //also which of the two it gives for NaN, and for two zeros with another sign
    for_each_type<float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_binary<type>("min", &simd_operations::float_min, [](const type left, const type right) { return left < right ? left : right; });
        expect_binary<type>("max", &simd_operations::float_max, [](const type left, const type right) { return left > right ? left : right; });
    });
}

TEST(simd_calculations, bitwise) {
    expect_operation<uint64_t>("and", [](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
        simd.bitwise_and(result, left, right);
    }, std::bit_and());
    expect_operation<uint64_t>("or", [](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
        simd.bitwise_or(result, left, right);
    }, std::bit_or());
    expect_operation<uint64_t>("xor", [](const simd_operations &simd, const machine_register result, const machine_register left, const machine_register right) {
        simd.bitwise_xor(result, left, right);
    }, std::bit_xor());
    expect_operation<uint64_t>("not", [](const simd_operations &simd, const machine_register result, const machine_register value, const machine_register) {
        simd.bitwise_not(result, value);
    }, [](const uint64_t value, const uint64_t) { return ~value; });
}

TEST(simd_calculations, shifts) {
    for_each_type<uint16_t, uint32_t, uint64_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_shift<type>("left", &simd_operations::shift_left, &simd_operations::shift_left, [](const type value, const uint32_t positions) { return static_cast<uint64_t>(value) << positions; });
        expect_shift<type>("right unsigned", &simd_operations::shift_right_unsigned, &simd_operations::shift_right_unsigned, [](const type value, const uint32_t positions) { return value >> positions; });
    });

    for_each_type<int16_t, int32_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_shift<type>("right signed", &simd_operations::shift_right_signed, &simd_operations::shift_right_signed, [](const type value, const uint32_t positions) { return value >> positions; });
    });
}

TEST(simd_calculations, compare_integers) {
    for_each_type<int8_t, int16_t, int32_t, int64_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_integer_comparison<type>("equal", integer_comparison::equal, std::equal_to());
        expect_integer_comparison<type>("not equal", integer_comparison::not_equal, std::not_equal_to());
        expect_integer_comparison<type>("less signed", integer_comparison::less_signed, std::less());
        expect_integer_comparison<type>("less equal signed", integer_comparison::less_equal_signed, std::less_equal());
    });

    for_each_type<uint8_t, uint16_t, uint32_t>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        expect_integer_comparison<type>("less unsigned", integer_comparison::less_unsigned, std::less());
        expect_integer_comparison<type>("less equal unsigned", integer_comparison::less_equal_unsigned, std::less_equal());
    });
}

TEST(simd_calculations, compare_numbers) {
    const auto expect_all = []<typename type, typename mask_type>(const type, const mask_type) {
        expect_float_comparison<type, mask_type>("equal", float_comparison::equal, std::equal_to());
        expect_float_comparison<type, mask_type>("not equal", float_comparison::not_equal, std::not_equal_to());
        expect_float_comparison<type, mask_type>("less", float_comparison::less, std::less());
        expect_float_comparison<type, mask_type>("less equal", float_comparison::less_equal, std::less_equal());
    };

    expect_all(float{}, uint32_t{});
    expect_all(double{}, uint64_t{});
}

TEST(simd_calculations, select) {
    for (const auto simd_type : simd_types) {
        const size_t word_count = get_word_count(simd_type);

        //the result is a new register, the mask, or one of the values
        for (size_t target = 0; target < 4; target++) {
            generated_code code([&](const generated_code &generated) {
                const machine_register registers[] = {generated.argument(0, simd_type), generated.argument(word_count, simd_type), generated.argument(word_count * 2, simd_type), generated.create(simd_type)};
                generated.code.simd.select(registers[0], {.result = registers[target], .if_true = registers[1], .if_false = registers[2]});
                generated.store_result(0, registers[target]);

                //the others are still the same
                for (size_t index = 0; index < 3; index++) {
                    if (index != target) {
                        generated.store_result(word_count * (index + 1), registers[index]);
                    }
                }
            }, true);

            //the bits of the mask do not have to be equal for a complete element
            const auto arguments = get_words(word_count * 3);
            const auto results = code.run(arguments, word_count * 4);

            for (size_t word = 0; word < word_count; word++) {
                EXPECT_EQ(results[word], (arguments[word] & arguments[word_count + word]) | (~arguments[word] & arguments[word_count * 2 + word])) << target;
            }

            for (size_t word = 0; word < word_count * 3; word++) {
                EXPECT_EQ(results[word_count + word], word / word_count == target ? 0 : arguments[word]) << target;
            }
        }
    }
}

TEST(simd_calculations, any_and_all) {
    for (const auto simd_type : simd_types) {
        const size_t bit_count = shade::get_bit_count(simd_type);
        generated_code code([&](const generated_code &generated) {
            const auto value = generated.argument(0, simd_type);
            const auto result = generated.create(machine_type::i8);
            generated.code.simd.any(result, value);
            generated.store_result(0, result);
            generated.code.simd.all(result, value);
            generated.store_result(1, result);
        }, true);

        std::vector<uint64_t> none(bit_count / 64);
        std::vector<uint64_t> every(bit_count / 64, ~uint64_t{0});
        EXPECT_EQ(code.run(none, 2), (std::vector<uint64_t>{0, 0}));
        EXPECT_EQ(code.run(every, 2), (std::vector<uint64_t>{1, 1}));

        for (size_t bit = 0; bit < bit_count; bit++) {
            none[bit / 64] ^= uint64_t{1} << (bit % 64);
            every[bit / 64] ^= uint64_t{1} << (bit % 64);
            EXPECT_EQ(code.run(none, 2), (std::vector<uint64_t>{1, 0})) << bit;
            EXPECT_EQ(code.run(every, 2), (std::vector<uint64_t>{1, 0})) << bit;
            none[bit / 64] = 0;
            every[bit / 64] = ~uint64_t{0};
        }
    }
}

TEST(simd_calculations, sum) {
    for_each_type<uint8_t, uint16_t, uint32_t, uint64_t, float, double>([](const auto example) {
        using type = std::remove_const_t<decltype(example)>;
        auto values = get_values<type>();

        //the rounding of these depends on the order
        for (const double value : {0.1, 1e7, 0.3, -1e7, 3.7, 1e16, -0.7, -1e16, 1e-9}) {
            values.push_back(static_cast<type>(static_cast<std::conditional_t<std::is_floating_point_v<type>, double, int64_t>>(value)));
        }

        for (const auto simd_type : simd_types) {
            generated_code code([&](const generated_code &generated) {
                const auto value = generated.argument(0, simd_type);
                const auto result = generated.create(get_machine_type<type>());
                generated.code.simd.sum(get_simd_element<type>(), result, value);
                generated.store_result(0, result);
                generated.store_result(1, value);
            }, true);

            for (size_t start = 0; start < values.size(); start++) {
                std::vector<type> elements;

                for (size_t index = 0; index < get_element_count<type>(simd_type); index++) {
                    elements.push_back(values[(start + index) % values.size()]);
                }

                const auto results = code.run(to_words(elements), 1 + get_word_count(simd_type));
                expect_same_elements<type>({from_result<type>(results[0])}, {add_neighbours(elements)}, std::format("start {}", start));
                expect_same_elements(get_elements<type>(results, simd_type, 1), elements, "operand");
            }
        }
    });
}

TEST(simd_calculations, integers_to_floats) {
    //halfway between two numbers, and next to it
    std::vector<uint32_t> values = get_integers<uint32_t>();

    for (const uint32_t highest : {0x0100'0000U, 0x0200'0000U, 0x4000'0000U, 0x7FFF'FF00U, 0x8000'0000U, 0xFFFF'FE00U, 0xABCD'0000U}) {
        for (const uint32_t distance : {0U, 1U, 2U, 3U, 32U, 63U, 64U, 65U, 127U, 128U, 129U, 192U, 255U, 256U, 384U, 385U}) {
            values.push_back(highest + distance);
            values.push_back(highest - distance);
        }
    }

    for (const auto simd_type : simd_types) {
        const size_t word_count = get_word_count(simd_type);
        generated_code code([&](const generated_code &generated) {
            const auto value = generated.argument(0, simd_type);
            const auto result = generated.create(simd_type);
            generated.code.simd.signed_to_float(result, value);
            generated.store_result(0, result);
            generated.code.simd.unsigned_to_float(result, value);
            generated.store_result(word_count, result);
            generated.code.simd.unsigned_to_float(value, value);
            generated.store_result(word_count * 2, value);
        }, true);

        for (size_t start = 0; start < values.size(); start++) {
            std::vector<uint32_t> elements;
            std::vector<float> from_signed;
            std::vector<float> from_unsigned;

            for (size_t index = 0; index < get_element_count<uint32_t>(simd_type); index++) {
                elements.push_back(values[(start + index) % values.size()]);
                from_signed.push_back(static_cast<float>(static_cast<int32_t>(elements.back())));
                from_unsigned.push_back(static_cast<float>(elements.back()));
            }

            const auto results = code.run(to_words(elements), word_count * 3);
            expect_same_elements(get_elements<float>(results, simd_type), from_signed, "signed");
            expect_same_elements(get_elements<float>(results, simd_type, word_count), from_unsigned, "unsigned");
            expect_same_elements(get_elements<float>(results, simd_type, word_count * 2), from_unsigned, "unsigned, result is operand");
        }
    }
}

TEST(simd_calculations, floats_to_integers) {
    expect_operation<float, int32_t>("signed", [](const simd_operations &simd, const machine_register result, const machine_register value, const machine_register) {
        simd.float_to_signed(result, value);
    }, [](const float value, const float) { return convert<int32_t>(value); });
    expect_operation<float, uint32_t>("unsigned", [](const simd_operations &simd, const machine_register result, const machine_register value, const machine_register) {
        simd.float_to_unsigned(result, value);
    }, [](const float value, const float) { return convert<uint32_t>(value); });
}
