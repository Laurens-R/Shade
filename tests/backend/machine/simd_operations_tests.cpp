//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <shared/limits.hpp>

#include "generated_code.hpp"
#include "simd_values.hpp"

using shade::machine_type;
using shade::simd_element;

namespace {
    /// The bits of a word that a type has.
    uint64_t limit_word(const uint64_t word, const machine_type type) {
        const auto count = shade::get_bit_count(type);

        return count >= 64 ? word : word & ((uint64_t{1} << count) - 1);
    }

    /// Overwrites the complete slot, and every register that a C function can change.
    void fill(void *const address, const int64_t size) {
        std::memset(address, 0x5A, static_cast<size_t>(size));
    }

    void call_fill(const shade::machine_code &code, const uint32_t size) {
        const auto slot = code.values.create_register(machine_type::i64);
        const auto function = code.values.create_register(machine_type::i64);
        const auto length = code.values.create_register(machine_type::i64);
        code.values.slot_address(slot, code.functions.create_slot(size, 8));
        code.values.constant(function, reinterpret_cast<uint64_t>(&fill));
        code.values.constant(length, size);
        code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64}}, {slot, length}, {});
    }

    /// Adds a function that uses more SIMD values than there are registers. It changes the upper part of the registers of which a function only has to keep the lower part. Returns the sum of its parameter and 1 to 40, for each element.
    void add_busy_function(const shade::machine_code &code, const shade::machine_function &function, const machine_type type) {
        const auto parameters = code.functions.begin_function(function);
        std::vector<shade::machine_register> values;

        for (uint64_t index = 1; index <= 40; index++) {
            const auto number = code.values.create_register(machine_type::i64);
            code.values.constant(number, index);
            values.push_back(code.values.create_register(type));
            code.simd.splat(simd_element::i64, values.back(), number);
        }

        for (const auto value : values) {
            code.simd.add(simd_element::i64, parameters[0], parameters[0], value);
        }

        code.functions.return_values({parameters[0]});
        code.functions.end_function();
    }

    constexpr uint64_t busy_sum = 820;

    template <typename type>
    void expect_splat() {
        for (const auto simd_type : simd_types) {
            generated_code code([&](const generated_code &generated) {
                const auto result = generated.create(simd_type);
                generated.code.simd.splat(get_simd_element<type>(), result, generated.argument(0, get_machine_type<type>()));
                generated.store_result(0, result);
            }, true);

            for (const auto value : get_values<type>()) {
                //also the same bits for NaN, because nothing is calculated
                const std::vector<type> expected(get_element_count<type>(simd_type), value);
                EXPECT_EQ(code.run({to_argument(value)}, get_word_count(simd_type)), to_words(expected)) << value;
            }
        }
    }
}

TEST(simd_operations, load_and_store) {
    for (const auto type : simd_types) {
        const size_t word_count = get_word_count(type);

        //also a negative distance, one that is not a multiple of anything, and ones that do not fit in an instruction of ARM64
        for (const int64_t offset : {0, 8, 16, 1, 15, -16, -32, -8, -1, 65'504, 65'520, 65'536, 65'544, 200'001}) {
            generated_code code([&](const generated_code &generated) {
                const auto value = generated.create(type);
                const auto copy = generated.create(type);
                generated.code.values.load(value, generated.argument(0, machine_type::i64), offset);
                generated.code.values.copy(copy, value);
                generated.code.values.store(generated.argument(1, machine_type::i64), offset, copy);
            }, true);

            constexpr size_t distance = 32;
            std::vector<uint8_t> source(200'001 + 3 * distance);
            std::vector<uint8_t> target(source.size());

            for (size_t index = 0; index < source.size(); index++) {
                source[index] = static_cast<uint8_t>(index * 7 + index / 251);
            }

            (void) code.run({reinterpret_cast<uint64_t>(source.data() + distance), reinterpret_cast<uint64_t>(target.data() + distance)});

            //only the bytes of the value have changed
            std::vector<uint8_t> expected(source.size());
            std::memcpy(expected.data() + distance + offset, source.data() + distance + offset, word_count * sizeof(uint64_t));
            EXPECT_EQ(target, expected) << offset;
        }
    }
}

TEST(simd_operations, load_and_store_in_a_slot) {
    for (const auto type : simd_types) {
        const size_t word_count = get_word_count(type);

        for (const uint32_t alignment : {8U, 16U}) {
            for (const uint32_t offset : {0U, 8U, 16U, 24U, 4U, 300U, 4096U}) {
                generated_code code([&](const generated_code &generated) {
                    const auto &values = generated.code.values;
                    const auto slot = generated.code.functions.create_slot(4096 + 32, alignment);
                    const auto address = generated.create(machine_type::i64);
                    const auto loaded = generated.create(type);
                    values.store_slot(slot, offset, generated.argument(0, type));
                    values.load_slot(loaded, slot, offset);
                    generated.store_result(0, loaded);
                    values.slot_address(address, slot);
                    values.load(loaded, address, offset);
                    generated.store_result(word_count, loaded);
                }, true);

                const auto words = get_words(word_count);
                auto expected = words;
                expected.append_range(words);
                EXPECT_EQ(code.run(words, word_count * 2), expected) << offset;
            }
        }
    }
}

TEST(simd_operations, splat) {
    expect_splat<uint8_t>();
    expect_splat<uint16_t>();
    expect_splat<uint32_t>();
    expect_splat<uint64_t>();
    expect_splat<float>();
    expect_splat<double>();
}

TEST(simd_operations, add_with_nan) {
    for (const auto type : simd_types) {
        generated_code code([&](const generated_code &generated) {
            const auto nan = generated.create(type);
            const auto one = generated.create(type);
            generated.code.simd.splat(simd_element::f64, nan, generated.argument(0, machine_type::f64));
            generated.code.simd.splat(simd_element::f64, one, generated.argument(1, machine_type::f64));
            generated.code.simd.add(simd_element::f64, one, one, nan);
            generated.store_result(0, one);
        }, true);

        for (const auto word : code.run({to_argument(std::numeric_limits<double>::quiet_NaN()), to_argument(1.0)}, get_word_count(type))) {
            EXPECT_TRUE(std::isnan(from_result<double>(word)));
        }
    }
}

TEST(simd_operations, more_values_than_registers) {
    //both sizes and ordinary values take turns, and every call changes the registers in another way
    constexpr machine_type types[] = {machine_type::simd256, machine_type::f64, machine_type::simd128, machine_type::i64, machine_type::simd256, machine_type::f32};
    constexpr size_t value_count = 90;

    for (const uint32_t call_count : {0U, 1U, 3U}) {
        shade::execution_state execution;
        shade::machine_code code(execution, true);
        const auto function = code.functions.create_function({.parameters = {machine_type::i64, machine_type::i64}});
        const auto busy128 = code.functions.create_function({.parameters = {machine_type::simd128}, .results = {machine_type::simd128}});
        const auto busy256 = code.functions.create_function({.parameters = {machine_type::simd256}, .results = {machine_type::simd256}});
        const auto parameters = code.functions.begin_function(function);
        std::vector<shade::machine_register> values;
        std::vector<uint64_t> expected;
        size_t word = 0;

        for (size_t index = 0; index < value_count; index++) {
            const auto type = types[index % std::size(types)];
            values.push_back(code.values.create_register(type));
            code.values.load(values.back(), parameters[0], static_cast<int64_t>(word * sizeof(uint64_t)));
            const size_t word_count = get_word_count(type);

            for (size_t part = 0; part < word_count; part++) {
                expected.push_back(limit_word(get_word(word + part), type));
            }

            word += word_count;
        }

        for (uint32_t index = 0; index < call_count; index++) {
            code.functions.call(busy256, {values[0]}, {values[0]});
            code.functions.call(busy128, {values[2]}, {values[2]});
            call_fill(code, 64);
        }

        //the first value has 4 words, and the third one comes after a single word
        for (const size_t changed : {0, 1, 2, 3, 5, 6}) {
            expected[changed] += call_count * busy_sum;
        }

        int64_t offset = 0;

        for (const auto value : values) {
            code.values.store(parameters[1], offset, value);
            offset += static_cast<int64_t>(get_word_count(value.type) * sizeof(uint64_t));
        }

        code.functions.return_values({});
        code.functions.end_function();
        add_busy_function(code, busy128, machine_type::simd128);
        add_busy_function(code, busy256, machine_type::simd256);

        const auto executable = code.finish();
        const auto arguments = get_words(word);
        std::vector<uint64_t> results(word);
        executable.run(code.get_address(function), reinterpret_cast<uint64_t>(arguments.data()), reinterpret_cast<uint64_t>(results.data()), 0);

        EXPECT_EQ(results, expected) << call_count;
    }
}

namespace {
    /// A call with SIMD values among its arguments. The first parameter, which is not in the list, is where the function stores the others.
    struct call_case {
        std::string name;
        std::vector<machine_type> parameters;
        machine_type result = machine_type::simd128;
    };

    std::vector<call_case> get_call_cases() {
        constexpr auto i8 = machine_type::i8;
        constexpr auto i32 = machine_type::i32;
        constexpr auto i64 = machine_type::i64;
        constexpr auto f32 = machine_type::f32;
        constexpr auto f64 = machine_type::f64;
        constexpr auto simd128 = machine_type::simd128;
        constexpr auto simd256 = machine_type::simd256;
        std::vector<call_case> cases = {
            {"one of 128", {simd128}, simd128},
            {"one of 256", {simd256}, simd256},
            {"with numbers", {f32, simd128, i64, simd256, f64, i8, simd128, f32}, simd256},
            //more than any platform passes in registers
            {"many of 128", std::vector(20, simd128), simd256},
            {"many of 256", std::vector(15, simd256), simd128},
            //the integers on the stack take 8 bytes or less, so the SIMD values after them need space in front
            {"after integers", {i64, i64, i64, i64, i64, i64, i64, i64, simd128, simd128, simd128, simd128, simd128, simd128, simd128, simd128, simd128, i64, simd128, i8, simd128, i32, simd128}, simd128},
            {"after numbers", {simd256, simd256, simd256, simd256, f32, simd256, f64, simd256, f32, f32, f32, simd128, f64, simd128, i8}, simd256},
        };

        //nine registers with numbers, and then each size on the stack after one of each type
        for (const auto type : {i8, i32, i64, f32, f64}) {
            std::vector<machine_type> parameters(9, f64);
            parameters.insert(parameters.end(), {i64, i64, i64, i64, i64, i64, i64, type, simd128, type, simd256, type, type, type, simd128});
            cases.push_back({std::format("after a type of {} bits", shade::get_bit_count(type)), parameters, simd256});
        }

        return cases;
    }

    /// Where the function needs its parameters, and how much of the stack it and its caller use.
    struct call_properties {
        bool is_used_after_call = false;
        bool is_called_by_address = false;
        bool keeps_frame_pointer = false;
        uint32_t slot_size = 64;
    };

    void expect_call(const call_case &test_case, const call_properties &properties) {
        shade::execution_state execution;
        shade::machine_code code(execution, true);
        shade::machine_signature signature{.parameters = {machine_type::i64}, .results = {test_case.result}};
        signature.parameters.append_range(test_case.parameters);
        const auto caller = code.functions.create_function({.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}});
        const auto callee = code.functions.create_function(signature);
        const auto busy = code.functions.create_function({.parameters = {machine_type::simd256}, .results = {machine_type::simd256}});

        //the caller loads the arguments, and stores the result and one argument that it still needs
        const auto addresses = code.functions.begin_function(caller);
        std::vector<shade::machine_register> arguments = {addresses[1]};
        std::vector<uint64_t> expected;
        size_t word = 0;

        for (const auto type : test_case.parameters) {
            arguments.push_back(code.values.create_register(type));
            code.values.load(arguments.back(), addresses[0], static_cast<int64_t>(word * sizeof(uint64_t)));

            for (size_t part = 0; part < get_word_count(type); part++) {
                expected.push_back(limit_word(get_word(word++), type));
            }
        }

        call_fill(code, properties.slot_size);
        const auto result = code.values.create_register(test_case.result);

        if (properties.is_called_by_address) {
            const auto address = code.values.create_register(machine_type::i64);
            code.values.code_address(address, callee);
            code.functions.call_address(address, signature, arguments, {result});
        } else {
            code.functions.call(callee, arguments, {result});
        }

        code.values.store(addresses[2], 0, result);
        code.values.store(addresses[2], 32, arguments.back());
        code.functions.return_values({});
        code.functions.end_function();

        //the function stores all of its parameters, and returns a value with the same element everywhere
        const auto parameters = code.functions.begin_function(callee);
        const auto store_parameters = [&] {
            int64_t offset = 0;

            for (size_t index = 1; index < parameters.size(); index++) {
                code.values.store(parameters[0], offset, parameters[index]);
                offset += static_cast<int64_t>(get_word_count(parameters[index].type) * sizeof(uint64_t));
            }
        };

        if (!properties.is_used_after_call) {
            store_parameters();
        }

        const auto number = code.values.create_register(machine_type::i64);
        code.values.constant(number, 5);
        const auto changed = code.values.create_register(machine_type::simd256);
        code.simd.splat(simd_element::i64, changed, number);
        code.functions.call(busy, {changed}, {changed});
        call_fill(code, properties.slot_size);

        if (properties.is_used_after_call) {
            store_parameters();
        }

        if (properties.keeps_frame_pointer) {
            code.functions.return_address(number);
        }

        const auto returned = code.values.create_register(test_case.result);
        code.values.constant(number, 77);
        code.simd.splat(simd_element::i64, returned, number);
        code.functions.return_values({returned});
        code.functions.end_function();
        add_busy_function(code, busy, machine_type::simd256);

        const auto executable = code.finish();
        const auto argument_words = get_words(word);
        std::vector<uint64_t> stored(word);
        std::vector<uint64_t> results(8);
        executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(argument_words.data()), reinterpret_cast<uint64_t>(stored.data()), reinterpret_cast<uint64_t>(results.data()));

        const auto name = std::format("{}, after call: {}, by address: {}, frame pointer: {}, slot: {}", test_case.name, properties.is_used_after_call, properties.is_called_by_address, properties.keeps_frame_pointer, properties.slot_size);
        EXPECT_EQ(stored, expected) << name;

        std::vector<uint64_t> expected_results(8);
        std::fill_n(expected_results.begin(), get_word_count(test_case.result), 77);
        const size_t last_count = get_word_count(test_case.parameters.back());
        std::copy(expected.end() - static_cast<ptrdiff_t>(last_count), expected.end(), expected_results.begin() + 4);
        EXPECT_EQ(results, expected_results) << name;
    }
}

TEST(simd_operations, parameters_and_results) {
    for (const auto &test_case : get_call_cases()) {
        for (const bool is_used_after_call : {false, true}) {
            for (const bool is_called_by_address : {false, true}) {
                for (const bool keeps_frame_pointer : {false, true}) {
                    expect_call(test_case, {is_used_after_call, is_called_by_address, keeps_frame_pointer});
                }
            }
        }
    }
}

TEST(simd_operations, parameters_in_large_stack_frames) {
    //around what an instruction of ARM64 reaches for values of 1, 2, 4, 8 and 16 bytes
    for (const uint32_t reach : {4096U, 8192U, 16'384U, 32'768U, 65'536U, 524'288U}) {
        for (uint32_t distance = 0; distance <= 720; distance += 88) {
            for (const auto &test_case : get_call_cases()) {
                expect_call(test_case, {.is_used_after_call = true, .keeps_frame_pointer = distance % 176 == 0, .slot_size = reach - distance});
            }
        }
    }
}

TEST(simd_operations, many_values_of_256_bits) {
    generated_code code([](const generated_code &generated) {
        std::vector<shade::machine_register> values;

        for (size_t index = 0; index < 40; index++) {
            values.push_back(generated.argument(index * 4, machine_type::simd256));
        }

        const auto address = generated.create(machine_type::i64);
        generated.code.values.slot_address(address, generated.code.functions.create_slot(16, 16));

        for (size_t index = 0; index < 40; index++) {
            generated.store_result(index * 4, values[index]);
        }

        generated.store_result(160, address);
    }, true);

    const auto words = get_words(160);
    auto results = code.run(words, 161);
    EXPECT_EQ(results.back() % 16, 0);
    results.pop_back();
    EXPECT_EQ(results, words);
}

TEST(simd_operations, too_many_parameters_or_results) {
    const auto begin_function = [](const shade::machine_signature &signature) {
        shade::execution_state execution;
        const shade::machine_code code(execution, true);
        (void) code.functions.begin_function(code.functions.create_function(signature));
    };

    EXPECT_THROW(begin_function({.parameters = std::vector(shade::limits::maximum_machine_parameter_count + 1, machine_type::simd128)}), shade::backend_exception);
    EXPECT_THROW(begin_function({.results = std::vector(3, machine_type::simd256)}), shade::backend_exception);
}

TEST(simd_operations, leaves_from_a_deeper_function) {
    shade::execution_state execution;
    shade::machine_code code(execution, true);
    const auto inner = code.functions.create_function({.parameters = {machine_type::simd256}});
    const auto outer = code.functions.create_function({.parameters = {machine_type::i64}});

    const auto value = code.values.create_register(machine_type::simd256);
    const auto outer_parameters = code.functions.begin_function(outer);
    code.values.load(value, outer_parameters[0], 0);
    code.functions.call(inner, {value}, {});
    code.functions.return_values({});
    code.functions.end_function();

    const auto parameters = code.functions.begin_function(inner);
    const auto slot = code.functions.create_slot(32, 16);
    const auto reason = code.values.create_register(machine_type::i64);
    code.values.store_slot(slot, 0, parameters[0]);
    code.values.load_slot(reason, slot, 24);
    code.functions.leave(reason, reason);
    code.functions.end_function();

    const auto executable = code.finish();
    const auto words = get_words(4);
    executable.run(code.get_address(outer), reinterpret_cast<uint64_t>(words.data()), 0, 0);

    EXPECT_EQ(execution.reason, words[3]);
    EXPECT_EQ(execution.stored_stack_pointer, 0);
}

TEST(simd_operations, numbers_give_the_same_in_a_program_with_simd) {
    //such a program uses other instructions for floating-point numbers on x64
    static constexpr size_t result_count = 64;
    const auto add_body = [](const generated_code &generated) {
        const auto &code = generated.code;
        size_t index = 0;
        const auto store = [&](const shade::machine_register value) {
            generated.store_result(index++, value);
        };

        for (const auto type : {machine_type::f64, machine_type::f32}) {
            auto left = generated.argument(0, machine_type::f64);
            auto right = generated.argument(1, machine_type::f64);

            if (type == machine_type::f32) {
                const auto smaller_left = generated.create(type);
                const auto smaller_right = generated.create(type);
                code.conversions.float_truncate(smaller_left, left);
                code.conversions.float_truncate(smaller_right, right);
                left = smaller_left;
                right = smaller_right;
                const auto extended = generated.create(machine_type::f64);
                code.conversions.float_extend(extended, left);
                store(extended);
            }

            const auto number = generated.create(type);
            const auto copy = generated.create(type);
            code.floats.add(number, left, right);
            store(number);
            code.floats.subtract(number, left, right);
            store(number);
            code.floats.multiply(number, left, right);
            store(number);
            code.floats.divide(number, left, right);
            store(number);
            code.floats.negate(number, left);
            store(number);
            //the result is the right operand
            code.values.copy(copy, right);
            code.floats.subtract(copy, left, copy);
            store(copy);
            code.values.constant(copy, type == machine_type::f64 ? std::bit_cast<uint64_t>(0.1) : std::bit_cast<uint32_t>(0.1F));
            store(copy);

            for (const auto kind : {shade::float_comparison::equal, shade::float_comparison::not_equal, shade::float_comparison::less, shade::float_comparison::less_equal}) {
                const auto condition = generated.create(machine_type::i8);
                code.comparisons.compare(kind, condition, left, right);
                store(condition);
                code.comparisons.select(condition, {.result = number, .if_true = left, .if_false = copy});
                store(number);
                code.comparisons.select_if(kind, left, right, {.result = number, .if_true = left, .if_false = copy});
                store(number);
            }

            const auto integer = generated.argument(2, machine_type::i64);
            code.conversions.signed_to_float(number, integer);
            store(number);
            code.conversions.unsigned_to_float(number, integer);
            store(number);

            for (const auto integer_type : {machine_type::i32, machine_type::i64}) {
                const auto converted = generated.create(integer_type);
                code.conversions.float_to_signed(converted, left);
                store(converted);
                code.conversions.float_to_unsigned(converted, left);
                store(converted);
            }
        }

        ASSERT_LE(index, result_count);
    };

    generated_code ordinary(add_body);
    generated_code with_simd(add_body, true);
    constexpr double numbers[] = {0.0, -0.0, 1.5, -2.5, 1e300, -1e19, 0x1p63, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::denorm_min()};

    for (const double left : numbers) {
        for (const double right : {1.5, -3.25, 1e10}) {
            for (const uint64_t integer : {uint64_t{0}, uint64_t{12'345}, ~uint64_t{0}, (uint64_t{1} << 63) + 1025}) {
                const std::vector<uint64_t> arguments = {to_argument(left), to_argument(right), integer};
                EXPECT_EQ(with_simd.run(arguments, result_count), ordinary.run(arguments, result_count)) << std::format("{} {} {}", left, right, integer);
            }
        }
    }
}
