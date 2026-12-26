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
#include "../meta/type_definition.hpp"
#include "../meta/value_converter.hpp"

namespace shade {
    analysis_context::analysis_context(compile_context &context) : p_context(context), p_type_checker(context.get_program_structure()) {
    }

    flow_tracker &analysis_context::get_flow() {
        return p_flow;
    }

    const type_checker &analysis_context::get_type_checker() const {
        return p_type_checker;
    }

    bool analysis_context::has_macros() const {
        return std::ranges::any_of(p_context.get_program_structure().get_functions(), &function_definition::is_macro);
    }

    module_definition *analysis_context::get_module() const {
        return p_module;
    }

    void analysis_context::enter_module(module_definition &module) {
        p_module = &module;
    }

    void analysis_context::add_error(const source_position &position, const cstring &message) {
        p_errors.push_back({.position = position, .message = message, .module = p_module});
    }

    void analysis_context::add_error(const function_definition &function, const source_position &position, const cstring &message) {
        p_errors.push_back({.position = position, .message = message, .module = nullptr, .function = &function});
    }

    void analysis_context::add_error(const ast_node &node, const cstring &message) {
        add_error(node.token->position, message);
    }

    bool analysis_context::has_error(const ast_node &node) const {
        return std::ranges::contains(p_errors, node.token->position, &found_error::position);
    }

    bool analysis_context::report(const type_error &error, const ast_node &value) {
        if (error.reason == type_error_reason::depends_on_generic) {
            return false;
        }

        add_error(error.node != nullptr ? *error.node : value, error.get_message());

        return true;
    }

    bool analysis_context::report(const std::expected<void, type_error> &result, const ast_node &value) {
        return !result && report(result.error(), value);
    }

    void analysis_context::add_conversion(const ast_node &node, const type_expression &type) {
        p_conversions.push_back({.node = &node, .type = type, .module = p_module});
    }

    void analysis_context::apply_conversions(const bool has_errors) {
        for (const auto &conversion : p_conversions) {
            if (has_errors || (conversion.module != nullptr && conversion.module->has_errors)) {
                continue;
            }

            //the walk only reads the AST, but it belongs to a definition that can be changed. A node stays in the same place, so the pointers to its parts remain valid.
            auto &node = const_cast<ast_node &>(*conversion.node);
            node = value_converter::convert_to_type(node, conversion.type);
        }

        p_conversions.clear();
    }

    function_definition *analysis_context::find_function(const function_definition *function) const {
        if (function == nullptr) {
            return nullptr;
        }

        const auto functions = p_context.get_program_structure().get_functions();
        const auto found = std::ranges::find(functions, function);

        return found != functions.end() ? *found : nullptr;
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
        if (auto *const registered_function = find_function(surrounding_function)) {
            mark(*registered_function);
        }
    }

    void analysis_context::log_sorted_errors() {
        std::ranges::stable_sort(p_errors, {}, &found_error::position);
        //several loops around the same code can find the same error
        const auto repeated_errors = std::ranges::unique(p_errors);
        p_errors.erase(repeated_errors.begin(), repeated_errors.end());

        for (const auto &error : p_errors) {
            if (auto *const function = find_function(error.function)) {
                const generic_use_scope use_scope(p_context, generic_use_scope::create_use(*function));
                p_context.log_error(error.position, error.message);
                mark(*function);
            } else {
                p_context.log_error(error.position, error.message);
            }
        }

        p_errors.clear();
    }

    bool analysis_context::log_errors(type_definition &type) {
        if (p_errors.empty()) {
            return false;
        }

        const generic_use_scope use_scope(p_context, generic_use_scope::create_use(type));
        log_sorted_errors();
        type.has_errors = true;

        return true;
    }

    bool analysis_context::log_errors(function_definition &function) {
        if (p_errors.empty()) {
            return false;
        }

        const generic_use_scope use_scope(p_context, generic_use_scope::create_use(function));
        log_sorted_errors();
        mark(function);

        return true;
    }

    void analysis_context::log_module_errors() {
        for (const auto &error : p_errors) {
            if (error.module != nullptr) {
                error.module->has_errors = true;
            }
        }

        log_sorted_errors();
        p_module = nullptr;
    }
} // shade
