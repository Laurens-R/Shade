//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/comparison_kind.hpp>
#include <compiler/backend/targets/native/machine/machine_constant.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>
#include <compiler/backend/targets/native/machine/value_selection.hpp>

#include "generated_code.hpp"

using shade::float_comparison;
using shade::integer_comparison;
using shade::machine_type;

namespace {
    /// Compares every pair, both with a result and with a jump.
    template <typename type, typename comparison>
    void expect_comparison(const comparison kind, const std::vector<type> &values, bool (*expected)(type, type)) {
        generated_code code([kind](generated_code &code) {
            const auto left = code.argument(0, get_machine_type<type>());
            const auto right = code.argument(1, get_machine_type<type>());
            const auto result = code.create(machine_type::i8);
            const auto has_jumped = code.create(machine_type::i8);
            const auto end = code.code.control.create_label();
            code.code.comparisons.compare(kind, result, left, right);
            code.code.values.constant(has_jumped, 1);
            code.code.comparisons.jump_if(kind, left, right, end);
            code.code.values.constant(has_jumped, 0);
            code.code.control.place_label(end);
            code.store_result(0, result);
            code.store_result(1, has_jumped);
        });

        for (const auto left : values) {
            for (const auto right : values) {
                const uint64_t is_true = expected(left, right) ? 1 : 0;

                EXPECT_EQ(code.run({to_argument(left), to_argument(right)}, 2), (std::vector{is_true, is_true})) << +left << " and " << +right;
            }
        }
    }

    /// The same, with the right operand as a constant.
    template <typename type>
    void expect_comparison_with_constant(const integer_comparison kind, const std::vector<type> &values, bool (*expected)(type, type)) {
        for (const auto right : values) {
            generated_code code([kind, right](generated_code &code) {
                //the bits that the type does not have do not count
                const shade::machine_constant constant{to_argument(right)};
                const auto left = code.argument(0, get_machine_type<type>());
                const auto result = code.create(machine_type::i8);
                const auto has_jumped = code.create(machine_type::i8);
                const auto end = code.code.control.create_label();
                code.code.comparisons.compare(kind, result, left, constant);
                code.code.values.constant(has_jumped, 1);
                code.code.comparisons.jump_if(kind, left, constant, end);
                code.code.values.constant(has_jumped, 0);
                code.code.control.place_label(end);
                code.store_result(0, result);
                code.store_result(1, has_jumped);
            });

            for (const auto left : values) {
                const uint64_t is_true = expected(left, right) ? 1 : 0;

                EXPECT_EQ(code.run({to_argument(left)}, 2), (std::vector{is_true, is_true})) << +left << " and " << +right;
            }
        }
    }

    template <typename type>
    void expect_every_integer_comparison(const integer_comparison kind, const std::vector<type> &values, bool (*expected)(type, type)) {
        expect_comparison<type>(kind, values, expected);
        expect_comparison_with_constant<type>(kind, values, expected);
    }

    template <typename type>
    void expect_integer_comparisons(const integer_comparison less, const integer_comparison less_equal) {
        using limits = std::numeric_limits<type>;
        //the last ones are around the limits of what fits in an instruction of ARM64 and x64
        const std::vector<type> values{0, 1, 2, static_cast<type>(-1), static_cast<type>(-2), limits::min(), limits::max(), static_cast<type>(limits::max() - 1), 127, static_cast<type>(128), static_cast<type>(4095), static_cast<type>(4096), static_cast<type>(4097), static_cast<type>(0xFF'F000), static_cast<type>(0x7FFF'FFFF), static_cast<type>(0x8000'0000)};

        expect_every_integer_comparison<type>(integer_comparison::equal, values, [](const type left, const type right) { return left == right; });
        expect_every_integer_comparison<type>(integer_comparison::not_equal, values, [](const type left, const type right) { return left != right; });
        expect_every_integer_comparison<type>(less, values, [](const type left, const type right) { return left < right; });
        expect_every_integer_comparison<type>(less_equal, values, [](const type left, const type right) { return left <= right; });
    }

    template <typename type>
    void expect_float_comparisons() {
        using limits = std::numeric_limits<type>;
        const std::vector<type> values{0, -type{0}, 1, -1, limits::infinity(), -limits::infinity(), limits::quiet_NaN(), limits::denorm_min(), limits::max()};

        expect_comparison<type>(float_comparison::equal, values, [](const type left, const type right) { return left == right; });
        expect_comparison<type>(float_comparison::not_equal, values, [](const type left, const type right) { return left != right; });
        expect_comparison<type>(float_comparison::less, values, [](const type left, const type right) { return left < right; });
        expect_comparison<type>(float_comparison::less_equal, values, [](const type left, const type right) { return left <= right; });
    }

    /// Two values that must come back with the same bits.
    template <typename type>
    std::vector<type> get_chosen_values() {
        using limits = std::numeric_limits<type>;

        if constexpr (std::is_floating_point_v<type>) {
            return {limits::quiet_NaN(), -type{0}, limits::infinity(), type{1}};
        } else {
            return {limits::min(), limits::max(), type{1}, type{0}};
        }
    }

    /// Makes code that chooses in every way: with the comparison, with its result, and with the result in the register of each of the two values.
    template <typename chosen>
    void add_selections(const generated_code &code, const auto &select_if, const auto &compare) {
        const auto type = get_machine_type<chosen>();
        const auto condition = code.create(machine_type::i8);
        compare(condition);

        for (size_t index = 0; index < 4; ++index) {
            const auto if_true = code.argument(2, type);
            const auto if_false = code.argument(3, type);
            const auto result = index < 2 ? code.create(type) : index == 2 ? if_true : if_false;
            const shade::value_selection values = {.result = result, .if_true = if_true, .if_false = if_false};
            index == 1 ? code.code.comparisons.select(condition, values) : select_if(values);
            code.store_result(index, result);
        }
    }

    template <typename compared, typename chosen>
    void expect_chosen(generated_code &code, const compared left, const compared right, const bool is_true) {
        const auto values = get_chosen_values<chosen>();

        for (size_t index = 0; index < values.size(); index += 2) {
            const auto expected = to_argument(is_true ? values[index] : values[index + 1]) & (~uint64_t{0} >> (64 - 8 * sizeof(chosen)));

            EXPECT_EQ(code.run({to_argument(left), to_argument(right), to_argument(values[index]), to_argument(values[index + 1])}, 4), std::vector(4, expected)) << +left << " and " << +right;
        }
    }

    template <typename compared, typename chosen>
    void expect_selection(const auto kind, const std::vector<compared> &values, bool (*expected)(compared, compared)) {
        generated_code code([kind](const generated_code &code) {
            const auto left = code.argument(0, get_machine_type<compared>());
            const auto right = code.argument(1, get_machine_type<compared>());

            add_selections<chosen>(code, [&](const shade::value_selection &selection) {
                code.code.comparisons.select_if(kind, left, right, selection);
            }, [&](const shade::machine_register condition) {
                code.code.comparisons.compare(kind, condition, left, right);
            });
        });

        for (const auto left : values) {
            for (const auto right : values) {
                expect_chosen<compared, chosen>(code, left, right, expected(left, right));
            }
        }
    }

    template <typename compared, typename chosen>
    void expect_selection_with_constant(const integer_comparison kind, const std::vector<compared> &values, bool (*expected)(compared, compared)) {
        for (const auto right : values) {
            generated_code code([kind, right](const generated_code &code) {
                const shade::machine_constant constant{to_argument(right)};
                const auto left = code.argument(0, get_machine_type<compared>());

                add_selections<chosen>(code, [&](const shade::value_selection &selection) {
                    code.code.comparisons.select_if(kind, left, constant, selection);
                }, [&](const shade::machine_register condition) {
                    code.code.comparisons.compare(kind, condition, left, constant);
                });
            });

            for (const auto left : values) {
                expect_chosen<compared, chosen>(code, left, right, expected(left, right));
            }
        }
    }

    template <typename compared, typename chosen>
    void expect_integer_selections() {
        using limits = std::numeric_limits<compared>;
        const std::vector<compared> values{0, 1, limits::min(), limits::max(), static_cast<compared>(4097)};
        const bool is_signed = limits::is_signed;

        const auto expect_kind = [&](const integer_comparison kind, bool (*const expected)(compared, compared)) {
            expect_selection<compared, chosen>(kind, values, expected);
            expect_selection_with_constant<compared, chosen>(kind, values, expected);
        };

        expect_kind(integer_comparison::equal, [](const compared left, const compared right) { return left == right; });
        expect_kind(integer_comparison::not_equal, [](const compared left, const compared right) { return left != right; });
        expect_kind(is_signed ? integer_comparison::less_signed : integer_comparison::less_unsigned, [](const compared left, const compared right) { return left < right; });
        expect_kind(is_signed ? integer_comparison::less_equal_signed : integer_comparison::less_equal_unsigned, [](const compared left, const compared right) { return left <= right; });
    }

    template <typename compared, typename chosen>
    void expect_float_selections() {
        using limits = std::numeric_limits<compared>;
        const std::vector<compared> values{0, -compared{0}, 1, -1, limits::infinity(), -limits::infinity(), limits::quiet_NaN()};

        expect_selection<compared, chosen>(float_comparison::equal, values, [](const compared left, const compared right) { return left == right; });
        expect_selection<compared, chosen>(float_comparison::not_equal, values, [](const compared left, const compared right) { return left != right; });
        expect_selection<compared, chosen>(float_comparison::less, values, [](const compared left, const compared right) { return left < right; });
        expect_selection<compared, chosen>(float_comparison::less_equal, values, [](const compared left, const compared right) { return left <= right; });
    }

    /// Chooses values of one type with every type that can be compared.
    template <typename chosen>
    void expect_selections() {
        expect_integer_selections<int8_t, chosen>();
        expect_integer_selections<int16_t, chosen>();
        expect_integer_selections<int32_t, chosen>();
        expect_integer_selections<int64_t, chosen>();
        expect_integer_selections<uint8_t, chosen>();
        expect_integer_selections<uint16_t, chosen>();
        expect_integer_selections<uint32_t, chosen>();
        expect_integer_selections<uint64_t, chosen>();
        expect_float_selections<float, chosen>();
        expect_float_selections<double, chosen>();
    }
}

TEST(comparison_operations, signed_integers) {
    expect_integer_comparisons<int8_t>(integer_comparison::less_signed, integer_comparison::less_equal_signed);
    expect_integer_comparisons<int16_t>(integer_comparison::less_signed, integer_comparison::less_equal_signed);
    expect_integer_comparisons<int32_t>(integer_comparison::less_signed, integer_comparison::less_equal_signed);
    expect_integer_comparisons<int64_t>(integer_comparison::less_signed, integer_comparison::less_equal_signed);
}

TEST(comparison_operations, unsigned_integers) {
    expect_integer_comparisons<uint8_t>(integer_comparison::less_unsigned, integer_comparison::less_equal_unsigned);
    expect_integer_comparisons<uint16_t>(integer_comparison::less_unsigned, integer_comparison::less_equal_unsigned);
    expect_integer_comparisons<uint32_t>(integer_comparison::less_unsigned, integer_comparison::less_equal_unsigned);
    expect_integer_comparisons<uint64_t>(integer_comparison::less_unsigned, integer_comparison::less_equal_unsigned);
}

TEST(comparison_operations, floating_point_numbers) {
    expect_float_comparisons<float>();
    expect_float_comparisons<double>();
}

TEST(comparison_operations, result_in_the_register_of_an_operand) {
    generated_code code([](generated_code &code) {
        const auto left = code.argument(0, machine_type::i8);
        code.code.comparisons.compare(integer_comparison::less_unsigned, left, left, code.argument(1, machine_type::i8));
        code.store_result(0, left);
    });

    EXPECT_EQ(code.run({3, 4}), std::vector<uint64_t>{1});
    EXPECT_EQ(code.run({4, 3}), std::vector<uint64_t>{0});
}

TEST(comparison_operations, jump_if_true_only_uses_the_bits_of_an_i8) {
    generated_code code([](generated_code &code) {
        const auto result = code.create(machine_type::i32);
        const auto end = code.code.control.create_label();
        const auto start = code.code.control.create_label();
        code.code.values.constant(result, 1);
        code.code.control.jump(start);
        code.code.control.place_label(start);
        code.code.control.jump_if_true(code.argument(0, machine_type::i8), end);
        code.code.values.constant(result, 0);
        code.code.control.place_label(end);
        code.store_result(0, result);
    });

    EXPECT_EQ(code.run({to_argument(uint8_t{1})}), std::vector<uint64_t>{1});
    EXPECT_EQ(code.run({to_argument(uint8_t{0})}), std::vector<uint64_t>{0});
}

TEST(comparison_operations, jump_if_true_and_false_for_each_integer) {
    for (const auto type : {machine_type::i8, machine_type::i16, machine_type::i32, machine_type::i64}) {
        generated_code code([type](generated_code &code) {
            const auto condition = code.argument(0, type);
            const auto is_true = code.create(machine_type::i32);
            const auto is_false = code.create(machine_type::i32);
            const auto first_end = code.code.control.create_label();
            const auto second_end = code.code.control.create_label();
            code.code.values.constant(is_true, 1);
            code.code.control.jump_if_true(condition, first_end);
            code.code.values.constant(is_true, 0);
            code.code.control.place_label(first_end);
            code.code.values.constant(is_false, 1);
            code.code.control.jump_if_false(condition, second_end);
            code.code.values.constant(is_false, 0);
            code.code.control.place_label(second_end);
            code.store_result(0, is_true);
            code.store_result(1, is_false);
        });
        const auto highest_bit = uint64_t{1} << (shade::get_bit_count(type) - 1);
        const auto other_bits = type == machine_type::i64 ? 0 : ~uint64_t{0} << shade::get_bit_count(type);

        EXPECT_EQ(code.run({other_bits}, 2), (std::vector<uint64_t>{0, 1}));
        EXPECT_EQ(code.run({other_bits | 1}, 2), (std::vector<uint64_t>{1, 0}));
        EXPECT_EQ(code.run({highest_bit}, 2), (std::vector<uint64_t>{1, 0}));
    }
}

TEST(comparison_operations, chosen_integers) {
    expect_selections<int8_t>();
    expect_selections<int16_t>();
    expect_selections<int32_t>();
    expect_selections<int64_t>();
}

TEST(comparison_operations, chosen_floating_point_numbers) {
    expect_selections<float>();
    expect_selections<double>();
}

TEST(comparison_operations, select_only_uses_the_bits_of_an_i8) {
    for (const auto type : {machine_type::i32, machine_type::f32, machine_type::f64}) {
        generated_code code([type](const generated_code &code) {
            const auto result = code.create(type);
            code.code.comparisons.select(code.argument(0, machine_type::i8), {.result = result, .if_true = code.argument(1, type), .if_false = code.argument(2, type)});
            code.store_result(0, result);
        });

        EXPECT_EQ(code.run({to_argument(uint8_t{1}), 5, 6}), std::vector<uint64_t>{5});
        EXPECT_EQ(code.run({to_argument(uint8_t{0}), 5, 6}), std::vector<uint64_t>{6});
    }
}
