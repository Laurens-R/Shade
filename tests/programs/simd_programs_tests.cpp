//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

namespace {
    struct element_type {
        std::string_view name;
        size_t size;
        /// Two lists with 8 numbers, which are repeated for every value.
        std::string_view left;
        std::string_view right;
        /// The type of the elements of a mask, and one that is true.
        std::string_view mask;
        std::string_view all_bits;
        std::vector<std::string_view> operators;
        std::vector<std::string_view> comparisons;
        /// A number of positions that is larger than the number of bits too.
        std::vector<std::string_view> shifts;
    };

    const std::vector<std::string_view> all_comparisons = {"==", "!=", "<", "<=", ">", ">="};

    const std::vector<element_type> element_types = {
        {"i8", 1, "-128, 127, 0, -1, 5, 100, -100, 7", "-1, 1, 0, -1, 6, 100, 100, -7", "u8", "255", {"+", "-", "&", "|", "^"}, all_comparisons, {}},
        {"u8", 1, "0, 255, 128, 127, 5, 200, 3, 7", "1, 255, 127, 128, 6, 100, 3, 9", "u8", "255", {"+", "-", "&", "|", "^"}, all_comparisons, {}},
        {"i16", 2, "-32768, 32767, 0, -1, 5, 300, -300, 7", "-1, 1, 0, -1, 6, 300, 300, -7", "u16", "65535", {"+", "-", "*", "&", "|", "^"}, all_comparisons, {"<<", ">>"}},
        {"u16", 2, "0, 65535, 32768, 32767, 5, 300, 3, 7", "1, 65535, 32767, 32768, 6, 300, 3, 9", "u16", "65535", {"+", "-", "*", "&", "|", "^"}, all_comparisons, {"<<", ">>"}},
        {"i32", 4, "-2147483648, 2147483647, 0, -1, 5, 70000, -70000, 7", "-1, 1, 0, -1, 6, 70000, 70000, -7", "u32", "4294967295", {"+", "-", "*", "&", "|", "^"}, all_comparisons, {"<<", ">>"}},
        {"u32", 4, "0, 4294967295, 2147483648, 2147483647, 5, 70000, 3, 7", "1, 4294967295, 2147483647, 2147483648, 6, 70000, 3, 9", "u32", "4294967295", {"+", "-", "*", "&", "|", "^"}, all_comparisons, {"<<", ">>"}},
        {"i64", 8, "-9223372036854775808, 9223372036854775807, 0, -1, 5, 5000000000, -5000000000, 7", "-1, 1, 0, -1, 6, 5000000000, 5000000000, -7", "u64", "18446744073709551615", {"+", "-", "&", "|", "^"}, all_comparisons, {"<<"}},
        {"u64", 8, "0, 18446744073709551615, 9223372036854775808, 9223372036854775807, 5, 5000000000, 3, 7", "1, 18446744073709551615, 9223372036854775807, 9223372036854775808, 6, 5000000000, 3, 9", "u64", "18446744073709551615", {"+", "-", "&", "|", "^"}, {"==", "!="}, {"<<", ">>"}},
        {"f32", 4, "0.1, -1.5, 16777216.0, 0.0, 3.0e38, 2.5, -7.0, 1.0", "0.2, -1.5, 1.0, 2.0, 3.0e38, 0.5, 3.0, 3.0", "u32", "4294967295", {"+", "-", "*", "/"}, all_comparisons, {}},
        {"f64", 8, "0.1, -1.5, 16777216.0, 0.0, 1.0e308, 2.5, -7.0, 1.0", "0.2, -1.5, 1.0, 2.0, 1.0e308, 0.5, 3.0, 3.0", "u64", "18446744073709551615", {"+", "-", "*", "/"}, all_comparisons, {}}
    };

    std::string repeat(const std::string_view list, const size_t count) {
        std::string text = "{ " + std::string(list);

        for (size_t index = 1; index < count; ++index) {
            text += ", " + std::string(list);
        }

        return text + " }";
    }

    /// Calls the action with the type, its name such as `simd128<i8>`, its number of elements, and two arrays `left` and `right` with enough numbers.
    void for_each_type(const auto &action) {
        for (const size_t size : {16, 32}) {
            for (const auto &type : element_types) {
                const size_t count = size / type.size;
                const size_t array_length = count + 8 - count % 8;
                const size_t list_count = count % 8 == 0 ? count / 8 : 1;
                const size_t length = count % 8 == 0 ? count : array_length;
                const auto arrays = std::format("{0}[{1}] left = {2}; {0}[{1}] right = {3};\n", type.name, length, repeat(type.left, list_count), repeat(type.right, list_count));
                action(type, std::format("simd{}<{}>", size * 8, type.name), count, arrays);
            }
        }
    }

    /// Statements that compare each element of `result` with a calculation for one element, and use `exit` with the code if one differs.
    std::string check_elements(const std::string_view result, const size_t count, const std::string_view expected, const size_t code) {
        return std::format("for (i32 i = 0; i < {}; i++) {{ if ({}[i] != {}) {{ exit {}; }} }}\n", count, result, expected, code);
    }
}

TEST(simd_programs, operators_calculate_each_element) {
    for_each_type([](const element_type &type, const std::string &simd, const size_t count, const std::string &arrays) {
        std::string statements = arrays + std::format("for (i32 first = 0; first + {1} <= i32(lengthof(left)); first += {1}) {{\n{0} a = simd_load<{0}>(left, first); {0} b = simd_load<{0}>(right, first);\n", simd, count);
        size_t code = 1;

        for (const auto operation : type.operators) {
            const auto expected = std::format("{}(left[first + i] {} right[first + i])", type.name, operation);
            statements += std::format("{{ {0} result = a {1} b; ", simd, operation) + check_elements("result", count, expected, code) + "}\n";
            statements += std::format("{{ {0} result = a; result {1}= b; ", simd, operation) + check_elements("result", count, expected, code + 1) + "}\n";
            statements += std::format("{{ {0} result = a {1} right[first]; ", simd, operation) + check_elements("result", count, std::format("{}(left[first + i] {} right[first])", type.name, operation), code + 2) + "}\n";
            code += 3;
        }

        for (const auto operation : type.comparisons) {
            statements += std::format("{{ simd{}<{}> result = a {} b; ", count * type.size * 8, type.mask, operation)
                          + check_elements("result", count, std::format("(left[first + i] {} right[first + i] ? {} : 0)", operation, type.all_bits), code) + "}\n";
            ++code;
        }

        for (const auto operation : type.shifts) {
            for (const std::string_view positions : {"0", "1", "15", "67"}) {
                const auto expected = std::format("{}(left[first + i] {} {})", type.name, operation, positions);
                statements += std::format("{{ {} result = a {} {}; ", simd, operation, positions) + check_elements("result", count, expected, code) + "}\n";
                statements += std::format("{{ u8 positions = {}; {} result = a; result {}= positions; ", positions, simd, operation) + check_elements("result", count, expected, code + 1) + "}\n";
                code += 2;
            }
        }

        expect_exit_code(statements + "}\nexit 0;", 0);
    });
}

TEST(simd_programs, operators_with_one_operand) {
    for_each_type([](const element_type &type, const std::string &simd, const size_t count, const std::string &arrays) {
        const bool is_floating_point = type.name.starts_with('f');
        std::string statements = arrays + std::format("{0} a = simd_load<{0}>(left, 0);\n", simd);

        if (!type.name.starts_with('u')) {
            statements += std::format("{{ {} result = -a; ", simd) + check_elements("result", count, std::format("{}(-left[i])", type.name), 1) + "}\n";
        }

        if (!is_floating_point) {
            statements += std::format("{{ {} result = ~a; ", simd) + check_elements("result", count, std::format("{}(~left[i])", type.name), 2) + "}\n";
        }

        expect_exit_code(statements + "exit 0;", 0);
    });
}

TEST(simd_programs, functions_for_all_elements) {
    for_each_type([](const element_type &type, const std::string &simd, const size_t count, const std::string &arrays) {
        const bool is_64_bit_integer = type.name.ends_with("64") && !type.name.starts_with('f');
        const auto mask = std::format("simd{}<{}>", count * type.size * 8, type.mask);
        std::string statements = arrays + std::format("{0} a = simd_load<{0}>(left, 0); {0} b = simd_load<{0}>(right, 0);\n", simd);

        if (!is_64_bit_integer) {
            statements += std::format("{{ {} result = simd_min(a, b); ", simd) + check_elements("result", count, "(left[i] < right[i] ? left[i] : right[i])", 1) + "}\n";
            statements += std::format("{{ {} result = simd_max(a, b); ", simd) + check_elements("result", count, "(left[i] > right[i] ? left[i] : right[i])", 2) + "}\n";
            statements += std::format("{{ {} result = simd_max(5, b); ", simd) + check_elements("result", count, "(5 > right[i] ? 5 : right[i])", 3) + "}\n";

            if (!type.name.starts_with('u')) {
                statements += std::format("{{ {} result = simd_abs(a); ", simd) + check_elements("result", count, std::format("(left[i] < 0 ? {}(-left[i]) : left[i])", type.name), 4) + "}\n";
            }
        }

        statements += std::format("{{ {} result = simd_select(a == b, a, b); ", simd) + check_elements("result", count, "(left[i] == right[i] ? left[i] : right[i])", 5) + "}\n";
        statements += std::format("{{ {} changed = b; changed[0] = a[0]; changed[1] = left[2]; if (!simd_any(a == changed) || simd_all(a == changed) || !simd_all(a == a) || simd_any(a != a)) {{ exit 6; }} }}\n", simd);
        statements += std::format("{{ {} bits; bits[{}] = 1; if (!simd_any(bits) || simd_all(bits)) {{ exit 7; }} if (simd_any({}())) {{ exit 8; }} }}\n", mask, count - 1, mask);

        //the neighbours are added first
        statements += std::format("{{ {0}[{1}] sums; for (i32 i = 0; i < {1}; i++) {{ sums[i] = left[i]; }} i32 count = {1}; while (count > 1) {{ count /= 2; for (i32 i = 0; i < count; i++) {{ sums[i] = {0}(sums[2 * i] + sums[2 * i + 1]); }} }} if (simd_sum(a) != sums[0]) {{ exit 9; }} }}\n", type.name, count);

        std::string reversed;
        std::string alternating;

        for (size_t index = 0; index < count; ++index) {
            const std::string separator = index == 0 ? "" : ", ";
            reversed += separator + std::to_string(count - 1 - index);
            alternating += separator + std::to_string(index / 2 + (index % 2 == 0 ? 0 : count));
        }

        statements += std::format("{{ {} result = simd_shuffle(a, {{ {} }}); ", simd, reversed) + check_elements("result", count, std::format("left[{} - i]", count - 1), 10) + "}\n";
        statements += std::format("{{ {} result = simd_shuffle(a, b, {{ {} }}); ", simd, alternating) + check_elements("result", count, "(i % 2 == 0 ? left[i / 2] : right[i / 2])", 11) + "}\n";
        expect_exit_code(statements + "exit 0;", 0);
    });
}

TEST(simd_programs, functions_for_floating_point_numbers) {
    for (const std::string type : {"f32", "f64"}) {
        for (const size_t size : {16, 32}) {
            const size_t count = size / (type == "f32" ? 4 : 8);
            const auto simd = std::format("simd{}<{}>", size * 8, type);
            const auto use = [&](const std::string_view function, const std::string_view number, const std::string_view expected) {
                const auto source = std::format("{0} x = {2}; {1} v = {1}(x); {1} result = {3}(v); for (i32 i = 0; i < {4}; i++) {{ if (result[i] != {5}) {{ exit 1; }} }} exit 0;", type, simd, number, function, count, expected);
                expect_exit_code(source, 0);
            };

            use("simd_floor", "-1.5", "-2.0");
            use("simd_ceil", "-1.5", "-1.0");
            use("simd_trunc", "-1.5", "-1.0");
            use("simd_round", "2.5", "2.0");
            use("simd_round", "-3.5", "-4.0");
            use("simd_sqrt", "6.25", "2.5");
        }
    }
}

TEST(simd_programs, special_floating_point_values) {
    for (const std::string type : {"f32", "f64"}) {
        const auto simd = type == "f32" ? "simd256<f32>" : "simd256<f64>";
        const auto variables = std::format("{0} zero = 0.0; {1} nan = {1}(zero) / zero; {1} one = {1}(1.0); ", type, simd);
        expect_exit_code(variables + "exit i32(simd_any(nan == nan)) + i32(simd_any(nan < one)) + i32(simd_any(nan >= one)) + i32(simd_all(nan != nan)) * 10;", 10);
        //the second value is chosen if one is NaN
        expect_exit_code(variables + "if (!simd_all(simd_min(nan, one) == 1.0)) { exit 1; } if (!simd_all(simd_max(one, nan) != nan)) { exit 2; } exit 0;", 0);
        expect_exit_code(variables + "exit simd_all(one / 0.0 == one / 0.0 + 1.0);", 1);
        expect_exit_code(variables + "exit simd_all(simd_sqrt(-one) != simd_sqrt(-one));", 1);
    }
}

TEST(simd_programs, conversions) {
    expect_exit_code("simd128<f32> a = { 1.5, 2.5, -1.0, 9.0 }; simd128<i32> b = simd128<i32>(a); exit b[0] * 1000 + b[1] * 100 + b[2] * 10 + b[3];", 2000 + 200 - 10 + 9);
    expect_exit_code("simd128<f32> a = { -5.0, 1.0e20, 3.5, 7.0 }; simd128<u32> b = simd128<u32>(a); exit b[0] == 0 && b[1] == 4294967295 && b[2] == 4 && b[3] == 7;", 1);
    expect_exit_code("simd256<i32> a = { 1, -2, 3, -4, 5, -6, 7, -8 }; simd256<f32> b = simd256<f32>(a) * 0.5; exit simd_sum(b) == -2.0 && b[7] == -4.0;", 1);
    expect_exit_code("simd128<u32> a = { 4294967295, 0, 1, 2 }; simd128<f32> b = simd128<f32>(a); exit b[0] == 4294967296.0 && b[3] == 2.0;", 1);
    expect_exit_code("simd128<f32> a = { 1.5, 2.5, -1.0, 9.0 }; exit simd_cast<simd128<u32>>(a)[0] == 1069547520;", 1);
    //the lowest bits come first
    expect_exit_code("simd128<u32> a = { 67305985, 0, 0, 255 }; simd128<u8> b = simd_cast<simd128<u8>>(a); exit b[0] == 1 && b[1] == 2 && b[2] == 3 && b[3] == 4 && b[12] == 255;", 1);
    expect_exit_code("simd128<i32> a = simd128<i32>(-1); exit simd_cast<simd128<u32>>(a)[2] == 4294967295;", 1);
}

TEST(simd_programs, ways_to_create_a_value) {
    expect_exit_code_of_statements("simd128<i32> v = { 1, 20, 300, 4000 }; exit simd_sum(v);", 4321);
    expect_exit_code_of_statements("i32 x = 20; simd128<i32> v = { 1, x, 300, x * 2 }; exit simd_sum(v);", 361);
    expect_exit_code_of_statements("simd128<i32> v; exit simd_sum(v);", 0);
    expect_exit_code_of_statements("simd128<i32> v = simd128<i32>(); exit simd_sum(v);", 0);
    expect_exit_code_of_statements("simd128<i32> v = simd128<i32>(7); exit simd_sum(v);", 28);
    expect_exit_code_of_statements("f64 x = 6.6; simd128<i32> v = simd128<i32>(x); exit simd_sum(v);", 28);
    expect_exit_code_of_statements("const i32 x = 3; simd128<i32> v = { x, x + 1, -x, 0 }; exit simd_sum(v) * 10 + v[1];", 44);
    expect_exit_code_of_statements("simd128<f32> v = { 0.1, -0.1, 1, 2 }; f32 x = 0.1; exit v[0] == x && v[1] == -x && v[2] == 1.0;", 1);
    expect_exit_code_of_statements("simd128<i32> v = simd128<i32>(3); exit i32(lengthof(v)) * 10 + i32(lengthof(simd256<u8>()));", 72);
}

TEST(simd_programs, values_in_a_list_are_evaluated_in_order) {
    expect_exit_code("i32 order = 0; func next(i32 x) -> i32 { order = order * 10 + x; return x; } func main() { simd128<i32> v = { next(1), 5, next(2), next(3) }; exit order * 100 + simd_sum(v); }", 12311);
}

TEST(simd_programs, elements_are_read_and_changed) {
    for (const std::string index : {"", "i32 first = 0; i32 second = 3; "}) {
        const std::string first = index.empty() ? "0" : "first";
        const std::string second = index.empty() ? "3" : "second";
        const auto statements = index + "simd128<i32> v = { 1, 2, 3, 4 }; v[" + first + "] = 50; v[" + second + "] += 6; v[" + second + "]++; v[" + first + "] *= 2; exit v[" + first + "] * 100 + v[" + second + "] * 10 + v[1] + v[2];";
        expect_exit_code_of_statements(statements, 10000 + 110 + 5);
    }
}

TEST(simd_programs, every_element_can_be_changed) {
    for_each_type([](const element_type &type, const std::string &simd, const size_t count, const std::string &) {
        std::string statements = std::format("{} v = {}(1);\n", simd, simd);

        for (size_t index = 0; index < count; ++index) {
            statements += std::format("v[{0}] = {0}; if (v[{0}] != {0}) {{ exit 1; }}\n", index);
        }

        expect_exit_code(statements + check_elements("v", count, std::format("{}(i)", type.name), 2) + "exit 0;", 0);
    });
}

TEST(simd_programs, element_outside_the_bounds) {
    for (const std::string index : {"4", "-1"}) {
        const std::string what = "main.shade:2: The index is out of bounds.";
        expect_runtime_error("i32 i = " + index + "; simd128<i32> v;\nexit v[i];", what);
        expect_runtime_error("i32 i = " + index + "; simd128<i32> v;\nv[i] = 1;", what);
        expect_runtime_error("i32 i = " + index + "; simd128<i32> v;\nv[i] += 1;", what);
    }
}

TEST(simd_programs, loading_and_storing_within_the_bounds) {
    const std::string source = R"(
func check(i32[] items, i32 i) -> i32 {
    simd128<i32> v = simd_load<simd128<i32>>(items, i);
    simd_store(items, i, v * 2);
    i32 sum = 0;
    foreach (i32 item in items) { sum += item; }
    return sum;
}
)";

    //the places that are loaded are added twice
    for (int32_t index = 0; index <= 2; ++index) {
        const auto call = source + "i32[6] items = { 1, 2, 3, 4, 5, 6 }; exit check(items, " + std::to_string(index) + ");";
        expect_exit_code(call, 21 + 4 * index + 10);
    }

    for (const auto index : {"-1", "3", "5", "6", "2147483647", "-2147483648"}) {
        const auto call = source + "i32[6] items = { 1, 2, 3, 4, 5, 6 }; exit check(items, " + index + ");";
        expect_runtime_error(call, "main.shade:3: The index is out of bounds.");
    }

    expect_runtime_error("i32 n = 3; owned i32[] items := i32[n];\nsimd_load<simd128<i32>>(items, 0);", "main.shade:2: The index is out of bounds.");
    //the largest index does not wrap around
    expect_runtime_error("i32[6] items; u64 i = 18446744073709551615;\nsimd_load<simd128<i32>>(items, i);", "main.shade:2: The index is out of bounds.");
    expect_runtime_error("i32[6] items; i64 i = 9223372036854775807;\nsimd_store(items, i, simd128<i32>());", "main.shade:2: The index is out of bounds.");
}

TEST(simd_programs, nothing_is_written_if_one_element_is_outside) {
    expect_exit_code("func main() { i32[6] items; ptr i32 p := ptr(items); simd_store(p, 2, simd128<i32>(5)); exit items[1] * 100 + items[2] * 10 + items[5]; }", 55);
    expect_exit_code("i32[5] items = { 1, 2, 3, 4, 5 }; simd_store(items, 1, simd_load<simd128<i32>>(items, 0)); exit items[0] * 10000 + items[1] * 1000 + items[2] * 100 + items[3] * 10 + items[4];", 11234);
}

TEST(simd_programs, values_are_passed_returned_and_stored) {
    expect_exit_code(R"(
struct particle { simd128<f32> place; i32 number; simd256<f32> other; }

func move(simd128<f32> place, simd128<f32> speed, f32 time) -> simd128<f32> { return place + speed * time; }
func wide(simd256<i32> a, i32 x, simd256<i32> b, simd128<i32> c) -> simd256<i32> { return a * x + b + simd_sum(c); }
func change(ref simd128<f32> v) { v += 1.0; v[1] = 9.0; }

func main() {
    particle p = { place = { 1.0, 2.0, 3.0, 4.0 }, number = 5, other = simd256<f32>() };
    p.place = move(p.place, simd128<f32>(2.0), 0.5);
    change(p.place);
    if (simd_sum(p.place) != 23.0 || p.number != 5 || simd_sum(p.other) != 0.0) { exit 1; }

    particle copy = p;
    copy.place[0] = 100.0;
    if (p.place[0] != 3.0 || copy.place[0] != 100.0) { exit 2; }

    simd256<i32> w = wide(simd256<i32>(2), 3, simd256<i32>(4), simd128<i32>(1));
    if (simd_sum(w) != 8 * 14) { exit 3; }

    simd128<i32>[3] items;
    for (i32 i = 0; i < 3; i++) { items[i] = simd128<i32>(i); items[i][2] = 10; }
    if (simd_sum(items[0] + items[1] + items[2]) != 39) { exit 4; }

    owned simd256<f32>[] numbers := simd256<f32>[4];
    numbers[3] = simd256<f32>(1.5);
    owned ref particle object := new particle();
    object.other = numbers[3];
    if (simd_sum(object.other) != 12.0) { exit 5; }

    ref func(simd128<i32>) -> simd128<i32> twice := (simd128<i32> v) -> simd128<i32> { return v * 2; };
    exit simd_sum(twice(items[2]));
}
)", 32);
}

TEST(simd_programs, values_in_other_places_of_the_language) {
    //a generic struct with a method
    expect_exit_code("struct box<T> { T value; func get() -> T { return this.value; } } func main() { box<simd128<i32>> b = { value = { 1, 2, 3, 4 } }; b.value[3] = 10; exit simd_sum(b.get()); }", 16);
    //an array in an array of structs, and a loop over all values
    expect_exit_code("simd256<i32>[3] items; for (i32 i = 0; i < 3; i++) { items[i] = simd256<i32>(i + 1); } i32 sum = 0; foreach (simd256<i32> item in items) { sum += simd_sum(item); } exit sum;", 48);
    //a lambda that keeps a copy, and one with a reference
    expect_exit_code("func main() { simd128<i32> v = { 1, 2, 3, 4 }; ref func(i32) -> i32 f := [v](i32 x) -> i32 { return simd_sum(v * x); }; v[0] = 100; exit f(2); }", 20);
    expect_exit_code("func main() { simd128<i32> v = { 1, 2, 3, 4 }; ref func(i32) -> i32 f := [ref v](i32 x) -> i32 { v[1] += x; return v[1]; }; f(5); exit simd_sum(v); }", 15);
    expect_exit_code("@macro func scale(simd128<i32> v, i32 x) -> simd128<i32> { return v * x + 1; } func main() { exit simd_sum(scale({ 1, 2, 3, 4 }, 3)); }", 34);
    //a `ref` and `ptr` to a value, where the index of the `ptr` is that of a complete value
    expect_exit_code("func main() { simd128<i32>[2] items = { simd128<i32>(1), { 5, 6, 7, 8 } }; ref simd128<i32> r := items[1]; r[0] = 50; ptr simd128<i32> p := ptr(items); p[0] = p[1] + r; exit items[0][0] + items[0][3] * 2 + r[1]; }", 138);
    expect_exit_code("func main() { simd128<i32> a = { 1, 2, 3, 4 }; simd128<i32> b <- a; exit simd_sum(b); }", 10);
    expect_exit_code("const simd128<i32> limits = { 1, 2, 3, 4 }; func main() { simd128<i32> v = limits; v += limits; exit simd_sum(v) + limits[3]; }", 24);
}

//more arguments and values than there are registers, also after another function has used them
TEST(simd_programs, many_values) {
    std::string parameters;
    std::string arguments;
    std::string sum;
    int32_t expected = 0;

    for (int32_t index = 0; index < 40; ++index) {
        const std::string separator = index == 0 ? "" : ", ";
        parameters += separator + std::format("simd256<i32> v{}", index);
        arguments += separator + std::format("a * {}", index);
        sum += std::format("total += v{} * count(1); ", index);
        expected += index * 2 * 8;
    }

    expect_exit_code("i32 calls = 0; func count(i32 x) -> i32 { calls += x; return x; } func add(" + parameters + ") -> simd256<i32> { simd256<i32> total; " + sum + "return total; } func main() { simd256<i32> a = simd256<i32>(2); exit simd_sum(add(" + arguments + ")) + calls; }", expected + 40);
}

TEST(simd_programs, a_value_can_be_chosen) {
    expect_exit_code("func test(bool c, simd128<i32> a, simd128<i32> b) -> simd128<i32> { simd128<i32> x = c ? a : b; if (c) { x[1] = 7; } return x; } func main() { simd128<i32> a = simd128<i32>(1); exit simd_sum(test(true, a, a * 2)) * 10 + simd_sum(test(false, a, a * 2)); }", 108);
}

TEST(simd_programs, default_value_and_generic_function) {
    expect_exit_code("func sum(simd128<i32> v = { 1, 2, 3, 4 }, simd128<i32> w = simd128<i32>(2)) -> i32 { return simd_sum(v + w); } func main() { exit sum(); }", 18);
    expect_exit_code("func twice<T>(T v) -> T { return v + v; } func main() { exit simd_sum(twice<simd128<i32>>({ 1, 2, 3, 4 })); }", 20);
    expect_exit_code("func total<T>(T[] items) -> T { simd128<T> sum; i32 i = 0; while (i + i32(lengthof(sum)) <= i32(lengthof(items))) { sum += simd_load<simd128<T>>(items, i); i += i32(lengthof(sum)); } return simd_sum(sum); } func main() { i32[9] items = { 1, 2, 3, 4, 5, 6, 7, 8, 100 }; exit total<i32>(items); }", 36);
}

TEST(simd_programs, the_host_cannot_use_a_type_with_a_simd_value) {
    shade::runtime runtime;
    ASSERT_TRUE(runtime.load(compile_source(R"(
struct particle { simd128<f32> place; }
func with_simd(simd128<f32> v) { }
func with_struct(ref particle p) { }
func with_function(ref func() -> simd128<f32> f) { }
@preserve func with_result() -> simd128<i32> { return simd128<i32>(); }
@preserve func plain(i32 x) -> i32 { return simd_sum(simd128<i32>(x)); }
)")));
    ASSERT_TRUE(runtime.run());
    EXPECT_FALSE(runtime.find_function<int32_t()>("with_result"));
    const auto plain = runtime.find_function<int32_t(int32_t)>("plain");
    ASSERT_TRUE(plain);
    EXPECT_EQ((*plain)(5), 20);

    struct particle { std::array<float, 4> place; };
    shade::runtime other;
    other.add_struct<particle>("particle").field<&particle::place>("place");
    const auto loaded = other.load(compile_source("struct particle { simd128<f32> place; } func main() { }"));
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().front().path, "particle");
    EXPECT_EQ(loaded.error().front().text, "The program has no struct `particle`.");
}
