//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#include "struct_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <ranges>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../generic_use_scope.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/range_keys.hpp"

#include "expression_parser.hpp"
#include "host_type.hpp"
#include "instance_parser.hpp"
#include "token_utils.hpp"
#include "type_expression_parser.hpp"
#include "typed_declaration_parser.hpp"

namespace shade {
    /// Adds the fields with a default value that the zero value of a type needs. The handled types prevent a loop if a struct contains itself, which is a separate error.
    static void add_fields_of_zero_value(const type_expression &type, std::vector<const type_definition *> &handled_types, std::vector<const variable_definition *> &needed_fields) {
        if (type.type == nullptr || type.is_stored_by_address() || std::ranges::contains(handled_types, type.type)) {
            return;
        }

        handled_types.push_back(type.type);

        for (const auto &field : type.type->fields) {
            if (field.variable_expression == nullptr) {
                add_fields_of_zero_value(field.type_declaration, handled_types, needed_fields);
            } else if (!std::ranges::contains(needed_fields, &field)) {
                needed_fields.push_back(&field);
            }
        }
    }

    static bool creates_elements(const ast_node &new_array) {
        return std::ranges::none_of(std::views::iota(size_t{0}, new_array.get_argument_node_count()), [&new_array](const size_t index) {
            return constant_evaluator::evaluate_integer(new_array.get_argument_node(index)) == 0;
        });
    }

    /// Adds the fields of which a value needs the default value, because a list in it creates their struct and leaves them out, or a new array creates it. Fields that are already in the result are not added again.
    static void add_needed_fields(const ast_node &value, std::vector<const variable_definition *> &needed_fields) {
        if (value.type == ast_node_types::initializer_list && value.related_type != nullptr) {
            for (const auto &field : value.related_type->fields) {
                const bool is_in_list = std::ranges::any_of(std::views::iota(size_t{0}, value.get_argument_node_count()), [&value, &field](const size_t index) {
                    return value.get_argument_node(index).get_child_node(0).value == field.name;
                });

                if (!is_in_list && field.variable_expression != nullptr && !std::ranges::contains(needed_fields, &field)) {
                    needed_fields.push_back(&field);
                }
            }
        }

        if (value.type == ast_node_types::array_alloc && creates_elements(value)) {
            std::vector<const type_definition *> handled_types;
            add_fields_of_zero_value(type_checker::get_created_element_type(value), handled_types, needed_fields);
        }

        for (size_t index = 0; index < value.get_argument_node_count(); ++index) {
            add_needed_fields(value.get_argument_node(index), needed_fields);
        }

        for (size_t index = 0; index < value.get_child_node_count(); ++index) {
            add_needed_fields(value.get_child_node(index), needed_fields);
        }
    }

    /// Whether the default value of a field needs itself again, directly or through those of other fields, so that it would be infinite.
    static bool has_infinite_default_value(const variable_definition &field) {
        std::vector<const variable_definition *> needed_fields;
        add_needed_fields(*field.variable_expression, needed_fields);

        //the list grows while it is being read
        for (size_t index = 0; index < needed_fields.size(); ++index) {
            if (needed_fields.at(index) == &field) {
                return true;
            }

            add_needed_fields(*needed_fields.at(index)->variable_expression, needed_fields);
        }

        return false;
    }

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

        auto field = typed_declaration_parser::parse(tokens, field_part, declaration_kinds::field, context, type.module_path, {.type = &type, .function = nullptr});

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
    }

    void struct_parser::parse_fields(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type) {
        for (const auto &member : ranges.child_results) {
            if (member.type_key == range_keys::statement_type_key) {
                parse_field(tokens, member, context, type);
            }
        }
    }

    bool struct_parser::complete_fields(const std::vector<language_token> &tokens, type_definition &type, compile_context &context) {
        if (type.are_fields_known) {
            return true;
        }

        if (type.layout == layout_state::in_progress) {
            return false;
        }

        //an instance needs the fields of its generic struct
        auto *const generic_type = type.generic_type != nullptr ? context.get_program_structure().get_type_definition(type.generic_type->full_path, type.generic_type->generic_parameter_count) : nullptr;

        if (generic_type != nullptr && !complete_fields(tokens, *generic_type, context)) {
            return false;
        }

        const generic_use_scope use_scope(context, generic_use_scope::create_use(type));
        type.layout = layout_state::in_progress;

        if (generic_type != nullptr) {
            instance_parser::fill_fields(type, context);
        } else {
            parse_fields(tokens, *type.related_token_capture, context, type);
        }

        type.are_fields_known = true;
        type.layout = layout_state::unknown;

        return true;
    }

    bool struct_parser::complete_layout(const std::vector<language_token> &tokens, type_definition &type, compile_context &context) {
        if (type.layout == layout_state::known) {
            return true;
        }

        if (!complete_fields(tokens, type, context) || type.layout == layout_state::in_progress) {
            return false;
        }

        type.layout = layout_state::in_progress;

        const bool are_fields_complete = std::ranges::all_of(type.fields, [&tokens, &context](const variable_definition &field) {
            return complete_layout(tokens, field.type_declaration, context);
        });

        if (!are_fields_complete) {
            type.layout = layout_state::unknown;
            return false;
        }

        const generic_use_scope use_scope(context, generic_use_scope::create_use(type));
        finish_layout(tokens, *type.related_token_capture, context, type);
        type.layout = layout_state::known;

        return true;
    }

    bool struct_parser::complete_layout(const std::vector<language_token> &tokens, const type_expression &type, compile_context &context) {
        const bool has_struct = !type.is_stored_by_address() && type.type != nullptr && type.type->is_struct;

        return !has_struct || complete_layout(tokens, *type.type, context);
    }

    void struct_parser::parse_default_lists(const std::vector<language_token> &tokens, compile_context &context, type_definition &type) {
        for (auto &field : type.fields) {
            if (const auto value = typed_declaration_parser::parse_default_list(tokens, field.type_declaration, field.variable_expression, field.declaration_end_token_index, host_type::type, &type, context)) {
                field.variable_expression = std::make_shared<ast_node>(*value);

                //the last default value of a circle completes it, so every circle is found exactly once
                if (value->node_state == ast_node_state::ok && has_infinite_default_value(field)) {
                    context.log_error(value->token->line, value->token->column, infinite_default_value_message);
                    field.variable_expression = std::make_shared<ast_node>(expression_parser::create_error_node());
                }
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
