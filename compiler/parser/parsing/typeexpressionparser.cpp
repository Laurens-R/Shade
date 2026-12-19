//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#include "typeexpressionparser.hpp"

#include <optional>

#include "../../lang/path_utils.hpp"
#include "../../lang/spelling.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/parsedranges.hpp"
#include "symbol_utils.hpp"

namespace shade {
    /// The combinations that are listed in the specification of types.
    static bool has_valid_modifiers(const type_expression &type) {
        if (type.is_owned) return type.is_ref && !type.is_const && !type.is_ptr;
        return !(type.is_ref && type.is_ptr);
    }

    /// The size between the brackets of a fixed array. Empty if it is not a single integer literal of at least 1.
    static std::optional<uint64_t> get_array_size(const std::vector<language_token> &tokens, const parsed_range &array_range) {
        if (array_range.to_token_index - array_range.from_token_index != 2) return std::nullopt;

        const auto &size_token = tokens[array_range.from_token_index + 1];
        if (size_token.kind != token_kind::number && size_token.kind != token_kind::character) return std::nullopt;

        const auto size = symbol_utils::get_integer_value(size_token.text);
        return size && *size > 0 ? size : std::nullopt;
    }

    std::expected<type_expression, type_expression_errors> type_expression_parser::parse(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index, compile_context &context, const cstring &current_namespace) {
        const auto parse_result = parse_methods::get_instance().type_expressions.try_capture(tokens, from_token_index, to_token_index);
        const auto type_name_range = parse_result.get_captured_range(range_keys::type_expression_typename);

        if (!parse_result.matched || !type_name_range) return std::unexpected(type_expression_errors::core_type_not_in_expression);

        const auto type_path = path_utils::get_path_from_tokens(tokens, type_name_range->from_token_index, type_name_range->to_token_index);
        auto * const core_type = context.get_program_structure().find_type_definition(type_path, current_namespace);

        //from here on it is certain that this is a type, so anything that is wrong with it is an error in the source
        if (core_type == nullptr) return std::unexpected(type_expression_errors::core_type_not_found_in_namespace);

        type_expression result;
        result.type = core_type;
        result.token_index_from = parse_result.range_from_index;
        result.token_index_to = parse_result.range_to_index;
        result.is_owned = parse_result.contains_key(range_keys::type_expression_owning);
        result.is_const = parse_result.contains_key(range_keys::type_expression_constant);
        result.is_ref = parse_result.contains_key(range_keys::type_expression_reference);
        result.is_ptr = parse_result.contains_key(range_keys::type_expression_pointer);
        result.is_dynamic_array = parse_result.contains_key(range_keys::type_expression_dynamic_array_range);

        if (!has_valid_modifiers(result)) {
            const auto &first_token = tokens[from_token_index];
            context.log_error(first_token.line, first_token.column, "Invalid combination of type modifiers.");
            result.is_valid = false;
        }

        if (const auto array_range = parse_result.get_captured_range(range_keys::type_expression_fixed_array_range)) {
            result.is_array = true;

            if (const auto array_size = get_array_size(tokens, *array_range)) {
                result.fixed_array_size = *array_size;
            } else {
                const auto &size_token = tokens[array_range->from_token_index + 1];
                context.log_error(size_token.line, size_token.column, "Invalid size specified for array. It must be an integer literal of at least 1; constants and calculations are not supported yet.");
                result.is_valid = false;
            }
        }

        return result;
    }
}
