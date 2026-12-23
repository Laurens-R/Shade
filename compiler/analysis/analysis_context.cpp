//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "analysis_context.hpp"

#include <algorithm>

#include "../ast/ast_node.hpp"
#include "../generic_use_scope.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/program_structure.hpp"

namespace shade {
    analysis_context::analysis_context(compile_context &context) : p_context(context), p_type_checker(context.get_program_structure()) {
    }

    flow_tracker &analysis_context::get_flow() {
        return p_flow;
    }

    const type_checker &analysis_context::get_type_checker() const {
        return p_type_checker;
    }

    void analysis_context::enter_module(module_definition &module) {
        p_module = &module;
    }

    void analysis_context::add_error(const source_position &position, const cstring &message) {
        p_errors.push_back({.position = position, .message = message, .module = p_module});
    }

    void analysis_context::add_error(const ast_node &node, const cstring &message) {
        add_error({.line = node.token->line, .column = node.token->column}, message);
    }

    void analysis_context::mark(function_definition &function) const {
        function.has_errors = true;

        if (!function.get_generated_origin()) {
            return;
        }

        const auto *surrounding_function = function.get_surrounding_function();

        if (surrounding_function == nullptr) {
            function.related_module->has_errors = true;
            return;
        }

        //the origin only has a constant pointer
        for (auto *const registered_function : p_context.get_program_structure().get_functions()) {
            if (registered_function == surrounding_function) {
                mark(*registered_function);
                return;
            }
        }
    }

    void analysis_context::log_sorted_errors() {
        std::ranges::stable_sort(p_errors, {}, &found_error::position);
        //several loops around the same code can find the same error
        const auto repeated_errors = std::ranges::unique(p_errors);
        p_errors.erase(repeated_errors.begin(), repeated_errors.end());

        for (const auto &error : p_errors) {
            p_context.log_error(error.position.line, error.position.column, error.message);
        }

        p_errors.clear();
    }

    void analysis_context::log_errors(function_definition &function) {
        if (p_errors.empty()) {
            return;
        }

        const generic_use_scope use_scope(p_context, generic_use_scope::create_use(function));
        log_sorted_errors();
        mark(function);
    }

    void analysis_context::log_module_errors() {
        for (const auto &error : p_errors) {
            error.module->has_errors = true;
        }

        log_sorted_errors();
        p_module = nullptr;
    }
} // shade
