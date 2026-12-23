//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "code_analyzer.hpp"

#include <tuple>
#include <vector>

#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/program_structure.hpp"

#include "analysis_context.hpp"
#include "checks/constant_field_check.hpp"
#include "checks/constructor_field_check.hpp"
#include "checks/moved_variable_check.hpp"
#include "checks/return_path_check.hpp"
#include "code_walker.hpp"

namespace shade {
    using all_checks = std::tuple<return_path_check, moved_variable_check, constructor_field_check, constant_field_check>;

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
                context.log_errors(*function);
            }
        };

        std::vector<module_definition *> modules = {structure.get_global_module()};
        modules.append_range(structure.get_modules());
        walker.walk_module_statements(modules);
        context.log_module_errors();

        analyze_functions(false);
        take_over_marks_of_templates(structure);
        analyze_functions(true);
    }
} // shade
