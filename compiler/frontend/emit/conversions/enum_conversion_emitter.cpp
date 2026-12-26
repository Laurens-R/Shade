//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "enum_conversion_emitter.hpp"

#include <algorithm>
#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"

namespace shade {
    enum_conversion_emitter::enum_conversion_emitter(function_context &context) : p_context(context) {
    }

    std::vector<enum_conversion_emitter::value_range> enum_conversion_emitter::get_ranges(const type_definition &type) {
        const bool is_signed = type.enum_type >= primitive_types::i8 && type.enum_type <= primitive_types::i64;
        std::vector<uint64_t> values;

        for (const auto &entry : type.enum_entries) {
            values.push_back(entry.value);
        }

        std::ranges::sort(values, [is_signed](const uint64_t first, const uint64_t second) {
            return is_signed ? static_cast<int64_t>(first) < static_cast<int64_t>(second) : first < second;
        });

        std::vector<value_range> ranges;

        for (const auto value : values) {
            //two names can have the same value
            if (!ranges.empty() && value - ranges.back().highest <= 1) {
                ranges.back().highest = value;
            } else {
                ranges.push_back({.lowest = value, .highest = value});
            }
        }

        return ranges;
    }

    register_number enum_conversion_emitter::is_in_range(const register_number value, const value_range &range) {
        auto &builder = p_context.builder;
        const auto type = builder.get_type(value);

        if (range.lowest == range.highest) {
            return builder.comparisons.equal(value, builder.constants.integer(type, range.lowest));
        }

        //a value below the range becomes a large number, so that one comparison is enough
        const auto distance = builder.integers.subtract(value, builder.constants.integer(type, range.lowest));

        return builder.comparisons.less_equal_unsigned(distance, builder.constants.integer(type, range.highest - range.lowest));
    }

    bool enum_conversion_emitter::needs_check(const type_expression &from, const type_expression &to) {
        return to.type != nullptr && to.type->is_enum && from.type != to.type;
    }

    void enum_conversion_emitter::check(const register_number value, const type_definition &type, const language_token &token) {
        p_context.set_position(token);
        check(value, type);
    }

    void enum_conversion_emitter::check(const register_number value, const type_definition &type) {
        auto &builder = p_context.builder;
        const auto ranges = get_ranges(type);
        auto result = is_in_range(value, ranges.front());

        if (ranges.size() > 1) {
            const auto end = builder.add_block({bytecode_type::boolean});

            for (size_t index = 1; index < ranges.size(); ++index) {
                const auto next = builder.add_block();
                builder.block_ends.branch(result, {.block = end, .arguments = {result}}, {.block = next, .arguments = {}});
                builder.set_block(next);
                result = is_in_range(value, ranges[index]);
            }

            builder.block_ends.jump(end, {result});
            builder.set_block(end);
            result = builder.get_parameter(end, 0);
        }

        builder.checks.check(result, runtime_error_kind::no_enum_name);
    }
} // shade
