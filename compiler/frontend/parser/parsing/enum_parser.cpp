//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include "enum_parser.hpp"

#include <format>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/range_keys.hpp"

#include "constant_expression_parser.hpp"

namespace shade {
    /// The message for a name of which the value does not fit in the integer type of the enum.
    static cstring get_does_not_fit_message(const type_definition &type) {
        return cstring(std::format("The value of this name does not fit in the type `{}` of the enum.", type_definition::get_for_primitive_type(type.enum_type).name.to_c_string()));
    }

    void enum_parser::parse_integer_type(const std::vector<language_token> &tokens, const parsed_ranges &ranges, type_definition &type, compile_context &context) {
        const auto type_range = ranges.get_captured_range(range_keys::enum_value_type);

        if (!type_range) {
            return;
        }

        const auto &type_token = tokens[type_range->from_token_index];
        const auto *const integer_type = context.get_program_structure().get_type_definition(type_token.text);

        if (integer_type == nullptr || !integer_type->is_integer()) {
            context.log_error(type_token.position, "The type of an enum must be an integer type.");
            return;
        }

        type.enum_type = integer_type->primitive_type;
    }

    std::optional<uint64_t> enum_parser::parse_value(const std::vector<language_token> &tokens, const token_part &value_part, const size_t name_index, declaration_scope &scope, const type_definition &type, compile_context &context) {
        const auto log_error = [&context](const language_token &token, const cstring &message) {
            context.log_error(token.position, message);
            return std::nullopt;
        };

        const auto value = constant_expression_parser::parse(tokens, value_part, {.type = host_type::declaration, .environment = &scope}, context);

        if (value.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        //an enum value is not an integer, but is reported as a missing conversion below
        const bool has_integer_type = value.related_type != nullptr && (value.related_type->is_integer() || value.related_type->is_enum || type_checker::is_character_literal(value));

        if (!constant_evaluator::is_constant(value) || !has_integer_type) {
            return log_error(tokens[value_part.from_token_index], "Expected a constant expression with an integer value.");
        }

        const auto integer_type_name = type_definition::get_for_primitive_type(type.enum_type).name;
        const type_expression target = {.type = context.get_program_structure().get_type_definition(integer_type_name)};

        //a literal takes the type of the enum if it fits, and every other value needs the same automatic conversion as for a variable
        if (constant_evaluator::is_literal(value)) {
            const auto bits = constant_evaluator::evaluate_bits(value, type.enum_type);
            const bool is_too_large = !bits && (bits.error().reason == type_error_reason::number_overflow || bits.error().reason == type_error_reason::calculation_overflow);

            if (is_too_large) {
                return log_error(tokens[name_index], get_does_not_fit_message(type));
            }
        } else if (!type_checker::can_convert(value, target)) {
            const type_error error = {.reason = type_error_reason::conversion_not_possible, .type_name = value.related_type_expression->get_name(), .other_type_name = target.get_name()};
            return log_error(tokens[name_index + 1], error.get_message());
        }

        return constant_expression_parser::calculate_bits(tokens, value, type.enum_type, context);
    }

    std::optional<uint64_t> enum_parser::parse_entry(const std::vector<language_token> &tokens, const token_part &part, declaration_scope &scope, const std::optional<uint64_t> previous_value, type_definition &type, compile_context &context) {
        const auto log_error = [&context](const language_token &token, const cstring &message) {
            context.log_error(token.position, message);
        };

        const auto &name_token = tokens[part.from_token_index];

        if (!token_utils::is_identifier(name_token)) {
            log_error(name_token, "Invalid name. Expected an identifier.");
            return previous_value;
        }

        if (type.find_enum_entry(name_token.text) != nullptr) {
            log_error(name_token, "This name already exists in this enum.");
            return previous_value;
        }

        //without a value of its own, a name has the next value
        const auto next_value = previous_value ? constant_evaluator::get_next_value(*previous_value, type.enum_type) : std::optional<uint64_t>{0};
        const size_t operator_index = part.from_token_index + 1;
        const bool has_value = operator_index < part.end_token_index;
        const bool is_value_valid = has_value && tokens[operator_index].has_spelling(spelling::variables::assignment) && operator_index + 1 < part.end_token_index;
        std::optional<uint64_t> value;

        if (has_value && !is_value_valid) {
            log_error(tokens[operator_index], cstring(std::format("Unexpected token after the name. Only `{}` with a value can follow it.", spelling::variables::assignment)));
        } else if (has_value) {
            value = parse_value(tokens, {operator_index + 1, part.end_token_index}, part.from_token_index, scope, type, context);
        } else if (!next_value) {
            log_error(name_token, get_does_not_fit_message(type));
        }

        //a name with an error keeps the value that it would have had without one, so that using it gives no further errors
        const uint64_t entry_value = value.value_or(next_value.value_or(previous_value.value_or(0)));
        type.enum_entries.push_back({.name = name_token.text, .name_position = name_token.position, .value = entry_value});

        return entry_value;
    }

    void enum_parser::parse_entries(const std::vector<language_token> &tokens, type_definition &type, compile_context &context) {
        const auto body = type.related_token_capture->get_captured_range(range_keys::enum_body);

        if (!body) {
            return;
        }

        //the range includes the braces
        const token_part contents = {body->from_token_index + 1, body->to_token_index};

        if (contents.is_empty()) {
            const auto &begin_token = tokens[body->from_token_index];
            context.log_error(begin_token.position, "An enum needs at least one name.");
            return;
        }

        const auto commas = token_utils::find_outside_brackets(tokens, contents, spelling::groups::group_separator_arguments);
        const auto parts = token_utils::split_at(contents, commas);
        auto *const module = type.related_module != nullptr ? type.related_module : context.get_program_structure().get_global_module();
        declaration_scope scope = {.module = module, .generics = {}, .enum_definition = &type};
        std::optional<uint64_t> previous_value;

        for (size_t index = 0; index < parts.size(); ++index) {
            if (!parts[index].is_empty()) {
                previous_value = parse_entry(tokens, parts[index], scope, previous_value, type, context);
                continue;
            }

            const bool is_last = index + 1 == parts.size();
            const auto &comma = tokens[is_last ? commas.back() : commas[index]];
            context.log_error(comma.position, is_last ? "There cannot be a comma after the last name." : "Expected a name.");
        }
    }

    bool enum_parser::complete_entries(const std::vector<language_token> &tokens, type_definition &type, compile_context &context) {
        if (type.layout == layout_state::known) {
            return true;
        }

        if (type.layout == layout_state::in_progress) {
            return false;
        }

        type.layout = layout_state::in_progress;
        parse_entries(tokens, type, context);
        type.layout = layout_state::known;

        return true;
    }
} // shade
