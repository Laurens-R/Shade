//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "function_value_builder.hpp"

#include <memory>
#include <string_view>
#include <utility>

#include "../../ast/variable_identity.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/definition_builder.hpp"
#include "../../meta/generated_origin.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/parsed_ranges.hpp"
#include "../scanning/range_keys.hpp"

namespace shade {
    namespace {
        /// Whether the value of a parameter goes to the external function without a copy. C never releases anything, so a parameter for C stays with the function around it.
        bool is_moved(const function_definition &external_function, const type_expression &type) {
            return !external_function.is_implemented_in_c() && (type.contains_string() || !type_checker::can_be_copied(type));
        }

        ast_node create_node(const ast_node_types type, const std::string_view value, const language_token &token) {
            ast_node node;
            node.type = type;
            node.token = &token;
            node.value = value;

            return node;
        }

        void set_type_of_definition(ast_node &node, type_expression &type) {
            node.related_type = type.type;
            node.related_type_expression = &type;
        }
    }

    std::vector<function_argument> function_value_builder::create_parameters(const function_definition &external_function) {
        std::vector<function_argument> parameters;

        for (const auto &argument : external_function.arguments) {
            auto type = argument.type;

            //the caller does not notice this, and a constant cannot be moved
            if (is_moved(external_function, type)) {
                type.is_const = false;
            }

            parameters.push_back({.name = argument.name, .type = type});
        }

        return parameters;
    }

    ast_node function_value_builder::create_argument(function_definition &value_function, const size_t index, const language_token &token) {
        auto &parameter = value_function.arguments[index];
        auto value = create_node(ast_node_types::variable_reference, parameter.name.to_std_string_view(), token);
        value.variable = {.kind = variable_kind::parameter, .index = index};
        set_type_of_definition(value, parameter.type);

        if (!is_moved(*value_function.generated_from->external_function, parameter.type)) {
            return value;
        }

        auto move = create_node(ast_node_types::move, spelling::variables::move_assignment, token);
        set_type_of_definition(move, parameter.type);
        move.add_child_node(std::move(value));

        return move;
    }

    ast_node function_value_builder::create_statement(function_definition &value_function, function_definition &external_function, const language_token &token) {
        auto call = create_node(ast_node_types::function_call, external_function.name.to_std_string_view(), token);
        call.related_function_definition = &external_function;
        set_type_of_definition(call, external_function.return_type);

        for (size_t index = 0; index < value_function.arguments.size(); ++index) {
            call.add_argument_node(create_argument(value_function, index, token));
        }

        if (!external_function.has_return_type) {
            return call;
        }

        auto statement = create_node(ast_node_types::return_statement, spelling::actions::keyword_return, token);
        statement.set_right_node(std::move(call));

        return statement;
    }

    function_definition &function_value_builder::get_value_function(function_definition &external_function, const std::vector<language_token> &tokens, compile_context &context) {
        if (external_function.value_function != nullptr) {
            return *external_function.value_function;
        }

        const auto &token = tokens[external_function.related_token_capture->get_captured_range(range_keys::function_name)->from_token_index];
        const source_position position = {.line = token.line, .column = token.column};
        const generated_origin origin = {.kind = generated_kind::external_function_value, .position = position, .external_function = &external_function};

        auto &value_function = definition_builder(context.get_program_structure()).create_function(origin, *external_function.related_module, create_parameters(external_function), external_function.return_type);
        value_function.end_of_body = position;
        value_function.ast = std::make_shared<std::vector<ast_node>>();
        value_function.ast->push_back(create_statement(value_function, external_function, token));
        external_function.value_function = &value_function;

        return value_function;
    }
} // shade
