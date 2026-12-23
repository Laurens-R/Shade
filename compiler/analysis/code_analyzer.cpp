//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "code_analyzer.hpp"

#include <memory>
#include <tuple>
#include <vector>

#include "../ast/ast_node.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"

#include "analysis_context.hpp"
#include "checks/call_argument_check.hpp"
#include "checks/constant_field_check.hpp"
#include "checks/constructor_field_check.hpp"
#include "checks/move_source_check.hpp"
#include "checks/moved_variable_check.hpp"
#include "checks/null_value_check.hpp"
#include "checks/ownership_check.hpp"
#include "checks/reference_target_check.hpp"
#include "checks/return_path_check.hpp"
#include "checks/value_copy_check.hpp"
#include "checks/value_type_check.hpp"
#include "code_walker.hpp"
#include "value_use.hpp"

namespace shade {
    /// The checks for a value are in the order in which they run, see /docs/compiler/code-analysis.md#checks-in-the-first-version.
    using all_checks = std::tuple<
        return_path_check,
        moved_variable_check,
        constructor_field_check,
        constant_field_check,
        null_value_check,
        move_source_check,
        ownership_check,
        reference_target_check,
        value_copy_check,
        value_type_check,
        call_argument_check>;

    /// Whether the body was parsed for certain types. This includes a function that was generated for such a body.
    static bool is_in_instance(const function_definition &function) {
        return function.get_source_function().generic_function != nullptr;
    }

    /// An error in a template has already been reported at the template, so it must not be repeated for each type.
    static void take_over_marks_of_templates(program_structure &structure) {
        //an instance is always added after its template, and a generated function after the one around it
        for (auto *const function : structure.get_functions()) {
            if (!is_in_instance(*function)) {
                continue;
            }

            const auto *const origin = function->generic_function != nullptr ? function->generic_function : function->get_surrounding_function();
            function->has_errors = function->has_errors || origin->has_errors;
        }
    }

    /// Walks through the default value of a field or parameter. Gives whether there was an error in it, which marks the definition.
    static bool analyze_default_value(std::shared_ptr<ast_node> &value, const type_expression &type, const value_place place, auto &definition, const bool is_instance, analysis_context &context, code_walker<all_checks> &walker) {
        //a value without a token has not been parsed, because the instance that it belongs to is not used
        if (value == nullptr || value->node_state != ast_node_state::ok || value->token == nullptr || !type.is_valid) {
            return false;
        }

        //an instance shares the value with its template, but it can need another conversion
        if (is_instance) {
            value = std::make_shared<ast_node>(value->create_deep_copy());
        }

        walker.walk_default_value(*value, type, place);
        const bool has_errors = context.log_errors(definition);
        context.apply_conversions(has_errors);

        return has_errors;
    }

    static void analyze_default_values(program_structure &structure, const bool are_instances, analysis_context &context, code_walker<all_checks> &walker) {
        for (auto *const type : structure.get_types()) {
            const bool is_instance = type->generic_type != nullptr;

            if (is_instance != are_instances || type->has_errors || (is_instance && type->generic_type->has_errors)) {
                continue;
            }

            for (auto &field : type->fields) {
                field.has_errors = analyze_default_value(field.variable_expression, field.type_declaration, value_place::assignment, *type, is_instance, context, walker);
            }
        }

        for (auto *const function : structure.get_functions()) {
            const bool is_unused = are_instances && !function->is_used;

            if (is_in_instance(*function) != are_instances || is_unused || function->has_errors) {
                continue;
            }

            for (auto &argument : function->arguments) {
                argument.has_errors = analyze_default_value(argument.default_value, argument.type, value_place::argument, *function, are_instances, context, walker);
            }
        }
    }

    code_analyzer::code_analyzer(compile_context &context) : p_context(context) {
    }

    void code_analyzer::analyze() {
        auto &structure = p_context.get_program_structure();
        analysis_context context(p_context);
        code_walker<all_checks> walker(context);

        const auto analyze_functions = [&structure, &context, &walker](const bool are_instances) {
            for (auto *const function : structure.get_functions()) {
                //an external function has no body, and neither has a function of an instance that is not used
                if (is_in_instance(*function) != are_instances || function->has_errors || function->ast == nullptr) {
                    continue;
                }

                walker.walk_function(*function);
                context.apply_conversions(context.log_errors(*function));
            }
        };

        analyze_default_values(structure, false, context, walker);
        take_over_marks_of_templates(structure);
        analyze_default_values(structure, true, context, walker);

        std::vector<module_definition *> modules = {structure.get_global_module()};
        modules.append_range(structure.get_modules());
        walker.walk_module_statements(modules);
        context.log_module_errors();
        context.apply_conversions(false);

        analyze_functions(false);
        take_over_marks_of_templates(structure);
        analyze_functions(true);

        //only a module-level statement can still get an error here
        walker.end_program();
        context.log_module_errors();
    }
} // shade
