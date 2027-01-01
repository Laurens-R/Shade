//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/simd_function.hpp>
#include <compiler/frontend/meta/simd_function_table.hpp>
#include <shared/utils/cstring.hpp>

#include "../parser/parsed_source.hpp"

//see /docs/language/types/simd.md: every table of the specification is written out here, and compared with what the type checker gives
namespace {
    const std::vector<std::string> all_elements = {"i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64", "f32", "f64"};
    const std::vector<std::string> integers = {"i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64"};
    const std::vector<std::string> floating_point = {"f32", "f64"};
    const std::vector<std::string> unsigned_integers = {"u8", "u16", "u32", "u64"};

    std::vector<std::string> without(const std::vector<std::string> &elements, const std::vector<std::string> &others) {
        std::vector<std::string> result;
        std::ranges::copy_if(elements, std::back_inserter(result), [&others](const std::string &element) { return !std::ranges::contains(others, element); });

        return result;
    }

    std::string get_mask(const std::string &element) {
        return "u" + element.substr(1);
    }

    /// The type of the statement in a function with the parameters `v` and `w` of this type, and a mask `m` for it. All errors if there are any.
    std::string get_type(const std::string &size, const std::string &element, const std::string_view statement) {
        parsed_source source(shade::cstring(std::format("func f({0}<{1}> v, {0}<{1}> w, {0}<{2}> m) {{\n{3}; }}", size, element, get_mask(element), statement).c_str()));
        return source.context.get_errors().empty() ? describe_type_of(source.get_function("f")->ast->at(0)) : source.describe_errors();
    }

    /// Checks a statement with every type of elements. `get_error` gives the message for the ones that it does not accept, from the name of the SIMD type.
    void expect_elements(const std::string_view statement, const std::vector<std::string> &accepted, const auto &get_result, const auto &get_error) {
        for (const std::string size : {"simd128", "simd256"}) {
            for (const auto &element : all_elements) {
                SCOPED_TRACE(std::format("{} with {}<{}>", statement, size, element));
                const auto type = std::format("{}<{}>", size, element);
                const auto result = get_type(size, element, statement);

                if (std::ranges::contains(accepted, element)) {
                    EXPECT_EQ(result, get_result(size, element));
                } else {
                    EXPECT_TRUE(result.ends_with(" " + get_error(type) + "\n") && std::ranges::count(result, '\n') == 1) << result;
                }
            }
        }
    }

    std::string get_same_type(const std::string &size, const std::string &element) {
        return std::format("{}<{}>", size, element);
    }

    std::string get_mask_type(const std::string &size, const std::string &element) {
        return std::format("{}<{}>", size, get_mask(element));
    }

    std::string get_operator_error(const std::string &type) {
        return std::format("This operator cannot be used with the type `{}`.", type);
    }
}

//see /docs/language/types/simd.md#operators
TEST(simd_rules, operators) {
    for (const auto &[operators, elements] : std::vector<std::pair<std::vector<std::string>, std::vector<std::string>>>{
        {{"+", "-"}, all_elements},
        {{"*"}, {"i16", "u16", "i32", "u32", "f32", "f64"}},
        {{"/"}, floating_point},
        {{"%"}, {}},
        {{"&", "|", "^"}, integers}
    }) {
        for (const auto &name : operators) {
            expect_elements("v " + name + " w", elements, get_same_type, get_operator_error);
            expect_elements("v " + name + "= w", elements, get_same_type, get_operator_error);
            expect_elements("v " + name + " 1", elements, get_same_type, get_operator_error);
            expect_elements("1 " + name + " v", elements, get_same_type, get_operator_error);
        }
    }

    expect_elements("v << 1", {"i16", "u16", "i32", "u32", "i64", "u64"}, get_same_type, get_operator_error);
    expect_elements("v >> 1", {"i16", "u16", "i32", "u32", "u64"}, get_same_type, get_operator_error);
    expect_elements("-v", without(all_elements, unsigned_integers), get_same_type, get_operator_error);
    expect_elements("~v", integers, get_same_type, get_operator_error);
}

//see /docs/language/types/simd.md#comparisons-and-masks
TEST(simd_rules, comparisons) {
    for (const std::string name : {"==", "!="}) {
        expect_elements("v " + name + " w", all_elements, get_mask_type, get_operator_error);
    }

    for (const std::string name : {"<", ">", "<=", ">="}) {
        expect_elements("v " + name + " w", without(all_elements, {"u64"}), get_mask_type, get_operator_error);
        expect_elements("1 " + name + " v", without(all_elements, {"u64"}), get_mask_type, get_operator_error);
    }

    expect_elements("simd_select(m, v, w)", all_elements, get_same_type, get_operator_error);
}

//see /docs/language/types/simd.md#functions
TEST(simd_rules, functions) {
    const std::vector<std::string> without_64_bit_integers = without(all_elements, {"i64", "u64"});

    for (const auto &[name, values, elements] : std::vector<std::tuple<std::string, std::string, std::vector<std::string>>>{
        {"simd_min", "v, w", without_64_bit_integers}, {"simd_max", "v, w", without_64_bit_integers}, {"simd_min", "v, 1", without_64_bit_integers}, {"simd_max", "1, v", without_64_bit_integers},
        {"simd_abs", "v", {"i8", "i16", "i32", "f32", "f64"}}, {"simd_sqrt", "v", floating_point}, {"simd_floor", "v", floating_point}, {"simd_ceil", "v", floating_point},
        {"simd_trunc", "v", floating_point}, {"simd_round", "v", floating_point}
    }) {
        expect_elements(std::format("{}({})", name, values), elements, get_same_type, [&name](const std::string &type) { return std::format("`{}` cannot be used with the type `{}`.", name, type); });
    }

    expect_elements("simd_sum(v)", all_elements, [](const auto &, const std::string &element) { return element; }, get_operator_error);
    expect_elements("v[0]", all_elements, [](const auto &, const std::string &element) { return element; }, get_operator_error);

    for (const std::string name : {"simd_any", "simd_all"}) {
        expect_elements(name + "(m)", all_elements, [](const auto &, const auto &) { return std::string("bool"); }, get_operator_error);
        expect_elements(name + "(v)", unsigned_integers, [](const auto &, const auto &) { return std::string("bool"); }, [](const std::string &type) {
            return std::format("The mask must be a `{}<{}>`, and a `{}` is not one.", type.substr(0, 7), get_mask(type.substr(8, type.size() - 9)), type);
        });
    }
}

//see /docs/language/types/simd.md#conversions
TEST(simd_rules, conversions) {
    for (const std::string size : {"simd128", "simd256"}) {
        for (const auto &from : all_elements) {
            for (const auto &target : all_elements) {
                const auto target_type = std::format("{}<{}>", size, target);
                const auto statement = target_type + "(v)";
                SCOPED_TRACE(from + " to " + target);
                const bool is_integer_to_float = (from == "i32" || from == "u32") && target == "f32";
                const bool is_float_to_integer = from == "f32" && (target == "i32" || target == "u32");

                EXPECT_EQ(get_type(size, from, statement), is_integer_to_float || is_float_to_integer ? target_type : std::format("2:{} A value of the type `{}<{}>` cannot be converted to `{}`.\n", target_type.size() + 2, size, from, target_type));
                EXPECT_EQ(get_type(size, from, std::format("simd_cast<{}>(v)", target_type)), target_type);
            }
        }
    }

    EXPECT_EQ(get_type("simd128", "f32", "simd_cast<simd256<f32>>(v)"), "2:25 `simd_cast` gives the same bits, and a `simd128<f32>` and a `simd256<f32>` do not have the same size.\n");
}

TEST(simd_rules, function_table) {
    for (const auto &function : shade::simd_function_table::get_functions()) {
        EXPECT_EQ(shade::simd_function_table::find(function.keyword), &function);
        EXPECT_EQ(&shade::simd_function_table::get(function.function), &function);
        EXPECT_LE(function.smallest_value_count, function.largest_value_count);
    }

    EXPECT_EQ(shade::simd_function_table::get_functions().size(), 16);
    EXPECT_EQ(shade::simd_function_table::find("simd_none"), nullptr);
    EXPECT_ANY_THROW(shade::simd_function_table::get(shade::simd_function::none));
}
