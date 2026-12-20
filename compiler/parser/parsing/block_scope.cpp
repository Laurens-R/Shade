//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include "block_scope.hpp"

#include "../../meta/function_definition.hpp"
#include "../../meta/module_definition.hpp"

namespace shade {
    block_scope::block_scope(const host_type host_environment_type, void *host_environment) {
        if (host_environment_type == host_type::function) {
            p_function = static_cast<function_definition *>(host_environment);
            p_first_variable_index = p_function->variables.size();
        } else if (host_environment_type == host_type::module_block) {
            p_module = static_cast<module_definition *>(host_environment);
            p_first_variable_index = p_module->variables.size();
        }
    }

    block_scope::~block_scope() {
        if (p_function != nullptr) {
            p_function->hide_variables_from(p_first_variable_index);
        } else if (p_module != nullptr) {
            p_module->hide_variables_from(p_first_variable_index);
        }
    }
} // shade
