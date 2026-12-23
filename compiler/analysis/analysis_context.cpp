//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "analysis_context.hpp"

#include <algorithm>

#include "../generic_use_scope.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/program_structure.hpp"

namespace shade {
    analysis_context::analysis_context(compile_context &context) : p_context(context) {
    }

    flow_tracker &analysis_context::get_flow() {
        return p_flow;
    }

    void analysis_context::add_error(const source_position &position, const cstring &message) {
        p_errors.push_back({.position = position, .message = message});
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

    void analysis_context::log_errors(function_definition &function) {
        if (p_errors.empty()) {
            return;
        }

        std::ranges::stable_sort(p_errors, {}, &found_error::position);
        //several loops around the same code can find the same error
        const auto repeated_errors = std::ranges::unique(p_errors);
        p_errors.erase(repeated_errors.begin(), repeated_errors.end());

        const generic_use_scope use_scope(p_context, generic_use_scope::create_use(function));

        for (const auto &error : p_errors) {
            p_context.log_error(error.position.line, error.position.column, error.message);
        }

        p_errors.clear();
        mark(function);
    }
} // shade
