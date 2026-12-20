//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#include "struct_parser.hpp"

#include <memory>

#include "../../ast/ast_node.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/range_keys.hpp"

#include "expression_parser.hpp"
#include "token_utils.hpp"
#include "type_expression_parser.hpp"
#include "typed_declaration_parser.hpp"

namespace shade {
    void struct_parser::parse_field(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type) {
        const auto statement_range = ranges.get_captured_range(range_keys::statement_expression);
        const bool is_private = ranges.contains_key(range_keys::private_keyword);

        if (!statement_range) {
            return;
        }

        //the last token of the range is the `;`
        const token_part field_part = {statement_range->from_token_index, statement_range->to_token_index};

        //a `;` without a field does nothing
        if (field_part.is_empty() && !is_private) {
            return;
        }

        auto field = typed_declaration_parser::parse(tokens, field_part, context, type.module_path, {.type = &type, .function = nullptr});

        if (field.name.is_empty()) {
            return;
        }

        const auto &name_token = tokens[field.name_token_index];

        if (type.find_field(field.name) != nullptr) {
            context.log_error(name_token.line, name_token.column, "A field with this name already exists in this struct.");
            return;
        }

        if (field.type.contains_by_value(type)) {
            context.log_error(name_token.line, name_token.column, contains_itself_message);
            field.type = type_expression::create_unknown(field.type.token_index_from, field.type.token_index_to);
        }

        type.add_field(field.name, field.type);
        type.fields.back().variable_expression = field.default_value;
        type.fields.back().is_private = is_private;
        type.fields.back().declaration_end_token_index = field_part.end_token_index;
        check_default_value(tokens, context, type.fields.back());
    }

    void struct_parser::check_default_value(const std::vector<language_token> &tokens, compile_context &context, variable_definition &field) {
        //an error in the template has already been logged, and must not be repeated for each instance
        if (field.variable_expression == nullptr || field.variable_expression->node_state != ast_node_state::ok) {
            return;
        }

        const auto result = type_checker::check_initial_value(*field.variable_expression, field.type_declaration);

        if (result || result.error().reason == type_error_reason::depends_on_generic) {
            return;
        }

        //the name follows the type, and the `=` follows the name
        const auto &assignment_token = tokens[field.type_declaration.token_index_to + 1];
        context.log_error(assignment_token.line, assignment_token.column, result.error().get_message());
        field.variable_expression = std::make_shared<ast_node>(expression_parser::create_error_node());
    }

    void struct_parser::parse_fields(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type) {
        for (const auto &member : ranges.child_results) {
            if (member.type_key == range_keys::statement_type_key) {
                parse_field(tokens, member, context, type);
            }
        }
    }

    void struct_parser::finish_layout(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type) {
        type.calculate_offsets();

        //a type that is too large itself is only reported at the place where that type is defined
        bool is_cause_in_field = false;

        for (const auto &field : type.fields) {
            const auto &field_type = field.type_declaration;

            if (field_type.get_size() < largest_size) {
                continue;
            }

            is_cause_in_field = true;

            if (field_type.has_valid_array_size()) {
                continue;
            }

            const auto &type_token = tokens[field_type.token_index_from];
            context.log_error(type_token.line, type_token.column, type_expression_parser::array_too_large_message);
        }

        if (is_cause_in_field || type.get_size() < largest_size) {
            return;
        }

        const auto name_range = ranges.get_captured_range(range_keys::struct_name);
        const auto &name_token = tokens[name_range ? name_range->from_token_index : ranges.range_from_index];
        context.log_error(name_token.line, name_token.column, "This struct is too large.");
    }
} // shade
