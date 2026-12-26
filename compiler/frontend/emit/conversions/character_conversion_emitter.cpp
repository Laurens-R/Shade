//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "character_conversion_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/utils/unicode.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "number_conversion_emitter.hpp"

namespace shade {
    namespace {
        constexpr uint64_t surrogate_count = unicode::last_surrogate - unicode::first_surrogate + 1;
        constexpr uint64_t code_point_count = unicode::largest_code_point + 1;

        static_assert(unicode::first_surrogate % surrogate_count == 0, "The bits of the first surrogate must not overlap with the position of a surrogate.");
        static_assert(code_point_count % 0x10000 == 0 && unicode::last_surrogate < 0x10000, "Changing the bits of the surrogates must not move a number across the largest code point.");

        bool is_primitive_type(const type_expression &type, const primitive_types primitive_type) {
            return type.type != nullptr && type.type->is_primitive && type.type->primitive_type == primitive_type;
        }
    }

    character_conversion_emitter::character_conversion_emitter(function_context &context) : p_context(context) {
    }

    register_number character_conversion_emitter::is_character(const register_number number) {
        auto &builder = p_context.builder;
        const auto type = builder.get_type(number);

        //this moves the surrogates to the lowest numbers. After the subtraction, they are very large, as negative numbers are, so that one comparison is enough.
        const auto moved = builder.integers.bitwise_xor(number, builder.constants.integer(type, unicode::first_surrogate));
        const auto distance = builder.integers.subtract(moved, builder.constants.integer(type, surrogate_count));

        return builder.comparisons.less_unsigned(distance, builder.constants.integer(type, code_point_count - surrogate_count));
    }

    bool character_conversion_emitter::makes_character(const type_expression &from, const type_expression &to) {
        return is_primitive_type(to, primitive_types::character) && !is_primitive_type(from, primitive_types::character);
    }

    std::optional<uint64_t> character_conversion_emitter::find_constant(const ast_node &conversion) {
        const auto &from = *conversion.get_child_node(0).related_type_expression;
        const auto &to = *conversion.related_type_expression;
        const bool is_from_character = is_primitive_type(from, primitive_types::character) && constant_evaluator::get_integer_type(to.type);

        if ((!is_from_character && !is_primitive_type(to, primitive_types::character)) || !constant_evaluator::is_constant(conversion)) {
            return std::nullopt;
        }

        const auto bits = constant_evaluator::evaluate_conversion(conversion, primitive_types::u64);

        return bits ? std::optional(*bits) : std::nullopt;
    }

    register_number character_conversion_emitter::convert(const register_number value, const type_expression &from, const type_expression &to) {
        auto &builder = p_context.builder;
        constexpr auto character_type = bytecode_type::i32;
        const auto from_size = get_size(type_translator::get_value_type(from));
        const auto number = from_size < get_size(character_type) ? number_conversion_emitter(p_context).convert(value, from, to) : value;

        //every `u8` is a character
        if (is_primitive_type(from, primitive_types::u8)) {
            return number;
        }

        //the highest bits also count, so they can only be removed after the check
        const auto is_valid = is_character(number);
        const auto character = from_size > get_size(character_type) ? builder.conversions.truncate(number, character_type) : number;
        const auto replacement = builder.constants.integer(character_type, unicode::replacement_character);
        const auto end = builder.add_block({character_type});
        builder.block_ends.branch(is_valid, {.block = end, .arguments = {character}}, {.block = end, .arguments = {replacement}});
        builder.set_block(end);

        return builder.get_parameter(end, 0);
    }
} // shade
