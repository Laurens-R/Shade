//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

// Compares the layout of structs with /docs/language/types.md#layout: the same as in C. The expected offsets, sizes and
// alignments are not written out, but come from the C++ compiler that builds this test. It uses the layout of C for every
// standard-layout struct.
//
// An empty struct is not compared, because C++ gives it a size of 1 and standard C does not have it.

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/meta/type_definition.hpp>
#include <compiler/meta/type_expression.hpp>

using shade::primitive_types;
using shade::type_definition;
using shade::type_expression;

/// What a `string`, a `ref` and a dynamic array look like in C.
struct c_address_with_length {
    void * address;
    uint64_t length;
};

enum c_color { c_red, c_green };

/// 6 bytes with an alignment of 2, so it ends with padding.
struct c_small_struct {
    uint8_t first;
    uint16_t second;
    uint8_t third;
};

/// 24 bytes with an alignment of 8, which comes from a struct inside it.
struct c_nested_struct {
    uint8_t first;
    struct {
        double value;
        uint8_t tag;
    } inner;
};

template<typename first_type, typename second_type>
struct c_struct_of_two {
    first_type first;
    second_type second;
};

template<typename first_type, typename second_type, typename third_type>
struct c_struct_of_three {
    first_type first;
    second_type second;
    third_type third;
};

/// A type in Shade, with its counterpart in C.
template<typename c_type>
struct type_pair {
    using c_counterpart = c_type;
    std::string name;
    type_expression shade_type;
};

/// Calls the function for each type pair in the tuple.
template<typename type_pairs, typename function>
void for_each_type(const type_pairs & pairs, const function & visit) {
    std::apply([&visit](const auto &... pair) { (visit(pair), ...); }, pairs);
}

struct struct_layout : testing::Test {
    type_definition bool_type = type_definition::get_for_primitive_type(primitive_types::boolean);
    type_definition i8_type = type_definition::get_for_primitive_type(primitive_types::i8);
    type_definition i16_type = type_definition::get_for_primitive_type(primitive_types::i16);
    type_definition i32_type = type_definition::get_for_primitive_type(primitive_types::i32);
    type_definition i64_type = type_definition::get_for_primitive_type(primitive_types::i64);
    type_definition u8_type = type_definition::get_for_primitive_type(primitive_types::u8);
    type_definition u16_type = type_definition::get_for_primitive_type(primitive_types::u16);
    type_definition u32_type = type_definition::get_for_primitive_type(primitive_types::u32);
    type_definition u64_type = type_definition::get_for_primitive_type(primitive_types::u64);
    type_definition f32_type = type_definition::get_for_primitive_type(primitive_types::f32);
    type_definition f64_type = type_definition::get_for_primitive_type(primitive_types::f64);
    type_definition string_type = type_definition::get_for_primitive_type(primitive_types::string);
    type_definition color_type = type_definition::create("color");
    type_definition small_struct = type_definition::create("small_struct");
    type_definition inner_struct = type_definition::create("inner_struct");
    type_definition nested_struct = type_definition::create("nested_struct");

    struct_layout() {
        color_type.is_struct = false;
        color_type.is_enum = true;

        small_struct.add_field("first", {.type = &u8_type});
        small_struct.add_field("second", {.type = &u16_type});
        small_struct.add_field("third", {.type = &u8_type});

        inner_struct.add_field("value", {.type = &f64_type});
        inner_struct.add_field("tag", {.type = &u8_type});
        nested_struct.add_field("first", {.type = &u8_type});
        nested_struct.add_field("inner", {.type = &inner_struct});
    }

    /// Every kind of type that a field can have.
    auto get_all_types() {
        return std::tuple{
            type_pair<bool>{"bool", {.type = &bool_type}},
            type_pair<int8_t>{"i8", {.type = &i8_type}},
            type_pair<int16_t>{"i16", {.type = &i16_type}},
            type_pair<int32_t>{"i32", {.type = &i32_type}},
            type_pair<int64_t>{"i64", {.type = &i64_type}},
            type_pair<uint8_t>{"u8", {.type = &u8_type}},
            type_pair<uint16_t>{"u16", {.type = &u16_type}},
            type_pair<uint32_t>{"u32", {.type = &u32_type}},
            type_pair<uint64_t>{"u64", {.type = &u64_type}},
            type_pair<float>{"f32", {.type = &f32_type}},
            type_pair<double>{"f64", {.type = &f64_type}},
            type_pair<c_address_with_length>{"string", {.type = &string_type}},
            type_pair<c_color>{"color", {.type = &color_type}},
            type_pair<uint8_t *>{"ptr u8", {.type = &u8_type, .is_ptr = true}},
            type_pair<uint8_t (*)[5]>{"ptr u8[5]", {.type = &u8_type, .fixed_array_size = 5, .is_array = true, .is_ptr = true}},
            type_pair<c_address_with_length>{"ref u8", {.type = &u8_type, .is_ref = true}},
            type_pair<c_address_with_length>{"u8[]", {.type = &u8_type, .is_dynamic_array = true}},
            type_pair<uint8_t[5]>{"u8[5]", {.type = &u8_type, .fixed_array_size = 5, .is_array = true}},
            type_pair<int32_t[3]>{"i32[3]", {.type = &i32_type, .fixed_array_size = 3, .is_array = true}},
            type_pair<c_address_with_length[2]>{"string[2]", {.type = &string_type, .fixed_array_size = 2, .is_array = true}},
            type_pair<c_small_struct>{"small_struct", {.type = &small_struct}},
            type_pair<c_small_struct[3]>{"small_struct[3]", {.type = &small_struct, .fixed_array_size = 3, .is_array = true}},
            type_pair<c_nested_struct>{"nested_struct", {.type = &nested_struct}},
            type_pair<c_nested_struct[2]>{"nested_struct[2]", {.type = &nested_struct, .fixed_array_size = 2, .is_array = true}}
        };
    }

    /// One type for each alignment, and types with a size that is not equal to their alignment.
    auto get_types_with_different_layouts() {
        return std::tuple{
            type_pair<uint8_t>{"u8", {.type = &u8_type}},
            type_pair<uint16_t>{"u16", {.type = &u16_type}},
            type_pair<uint32_t>{"u32", {.type = &u32_type}},
            type_pair<uint64_t>{"u64", {.type = &u64_type}},
            type_pair<c_address_with_length>{"string", {.type = &string_type}},
            type_pair<uint8_t[5]>{"u8[5]", {.type = &u8_type, .fixed_array_size = 5, .is_array = true}},
            type_pair<c_small_struct>{"small_struct", {.type = &small_struct}},
            type_pair<c_nested_struct>{"nested_struct", {.type = &nested_struct}}
        };
    }

    /// Compares a struct with its counterpart in C, also after its offsets have been calculated again.
    template<typename c_struct>
    static void expect_layout_of(type_definition & type, const std::vector<size_t> & c_offsets) {
        static_assert(std::is_standard_layout_v<c_struct>, "C++ only guarantees the layout of C for a standard-layout struct");

        const auto compare = [&type, &c_offsets] {
            ASSERT_EQ(type.fields.size(), c_offsets.size());
            for (size_t index = 0; index < c_offsets.size(); ++index) {
                EXPECT_EQ(type.fields[index].offset, c_offsets[index]) << "field " << index;
            }
            EXPECT_EQ(type.get_size(), sizeof(c_struct));
            EXPECT_EQ(type.get_alignment(), alignof(c_struct));
        };

        compare();
        type.calculate_offsets();
        compare();
    }
};

TEST_F(struct_layout, types_have_the_size_and_alignment_of_c) {
    for_each_type(get_all_types(), [](const auto & pair) {
        using c_type = typename std::remove_cvref_t<decltype(pair)>::c_counterpart;
        EXPECT_EQ(pair.shade_type.get_size(), sizeof(c_type)) << pair.name;
        EXPECT_EQ(pair.shade_type.get_alignment(), alignof(c_type)) << pair.name;
    });
}

TEST_F(struct_layout, structs_used_by_the_other_tests) {
    expect_layout_of<c_small_struct>(small_struct, {
        offsetof(c_small_struct, first), offsetof(c_small_struct, second), offsetof(c_small_struct, third)
    });
    expect_layout_of<c_nested_struct>(nested_struct, {offsetof(c_nested_struct, first), offsetof(c_nested_struct, inner)});
}

TEST_F(struct_layout, every_combination_of_two_types) {
    const auto types = get_all_types();

    for_each_type(types, [&types](const auto & first) {
        for_each_type(types, [&first](const auto & second) {
            using c_struct = c_struct_of_two<
                typename std::remove_cvref_t<decltype(first)>::c_counterpart,
                typename std::remove_cvref_t<decltype(second)>::c_counterpart>;
            SCOPED_TRACE(first.name + ", " + second.name);

            auto type = type_definition::create("sample");
            type.add_field("first", first.shade_type);
            type.add_field("second", second.shade_type);
            expect_layout_of<c_struct>(type, {offsetof(c_struct, first), offsetof(c_struct, second)});
        });
    });
}

//with three fields, the alignment of the struct can come from a field that is not next to the padding
TEST_F(struct_layout, every_combination_of_three_layouts) {
    const auto types = get_types_with_different_layouts();

    for_each_type(types, [&types](const auto & first) {
        for_each_type(types, [&types, &first](const auto & second) {
            for_each_type(types, [&first, &second](const auto & third) {
                using c_struct = c_struct_of_three<
                    typename std::remove_cvref_t<decltype(first)>::c_counterpart,
                    typename std::remove_cvref_t<decltype(second)>::c_counterpart,
                    typename std::remove_cvref_t<decltype(third)>::c_counterpart>;
                SCOPED_TRACE(first.name + ", " + second.name + ", " + third.name);

                auto type = type_definition::create("sample");
                type.add_field("first", first.shade_type);
                type.add_field("second", second.shade_type);
                type.add_field("third", third.shade_type);
                expect_layout_of<c_struct>(type, {
                    offsetof(c_struct, first), offsetof(c_struct, second), offsetof(c_struct, third)
                });
            });
        });
    });
}

//a struct can be used as the type of a field before its own fields are known
TEST_F(struct_layout, nested_struct_gets_its_fields_later) {
    using c_inner = c_struct_of_two<uint8_t, uint64_t>;
    using c_middle = c_struct_of_two<c_inner, uint8_t>;
    using c_outer = c_struct_of_three<uint8_t, c_middle, uint8_t>;

    auto inner = type_definition::create("inner");
    auto middle = type_definition::create("middle");
    auto outer = type_definition::create("outer");
    outer.add_field("first", {.type = &u8_type});
    outer.add_field("second", {.type = &middle});
    outer.add_field("third", {.type = &u8_type});
    middle.add_field("first", {.type = &inner});
    middle.add_field("second", {.type = &u8_type});
    inner.add_field("first", {.type = &u8_type});
    inner.add_field("second", {.type = &u64_type});

    //the size does not depend on whether the offsets have been calculated again
    EXPECT_EQ(inner.get_size(), sizeof(c_inner));
    EXPECT_EQ(middle.get_size(), sizeof(c_middle));
    EXPECT_EQ(outer.get_size(), sizeof(c_outer));

    //and the order in which the structs are calculated again does not matter
    outer.calculate_offsets();
    middle.calculate_offsets();
    expect_layout_of<c_outer>(outer, {offsetof(c_outer, first), offsetof(c_outer, second), offsetof(c_outer, third)});
    expect_layout_of<c_middle>(middle, {offsetof(c_middle, first), offsetof(c_middle, second)});
}

TEST_F(struct_layout, monomorphized_struct) {
    auto parameter_type = type_definition::create("T");
    parameter_type.is_struct = false;
    parameter_type.is_generic_type = true;

    auto box_type = type_definition::create("box");
    box_type.is_generic_type = true;
    box_type.generics = {"T"};
    box_type.add_field("first", {.type = &u8_type});
    box_type.add_field("second", {.type = &parameter_type});
    box_type.add_field("third", {.type = &parameter_type, .fixed_array_size = 3, .is_array = true});

    const auto expect_layout_with = [&box_type]<typename c_type>(type_definition & argument) {
        using c_struct = c_struct_of_three<uint8_t, c_type, c_type[3]>;
        SCOPED_TRACE(argument.name.to_c_string());

        auto result = box_type.monomorphize({&argument});
        ASSERT_TRUE(result.has_value());
        expect_layout_of<c_struct>(*result, {
            offsetof(c_struct, first), offsetof(c_struct, second), offsetof(c_struct, third)
        });
    };

    expect_layout_with.template operator()<uint8_t>(u8_type);
    expect_layout_with.template operator()<uint16_t>(u16_type);
    expect_layout_with.template operator()<double>(f64_type);
    expect_layout_with.template operator()<c_address_with_length>(string_type);
    expect_layout_with.template operator()<c_color>(color_type);
    expect_layout_with.template operator()<c_small_struct>(small_struct);
    expect_layout_with.template operator()<c_nested_struct>(nested_struct);
}
