//
// Created by laure on 11/09/2026.
//

#include "function_definition.hpp"

#include <compiler/lang/path_utils.hpp>
#include "compiler/exceptions.hpp"
#include "type_definition.hpp"

namespace shade
{
    function_definition function_definition::create(const cstring &full_path, bool is_method) {
        function_definition result;

        result.full_path = full_path;
        result.name = path_utils::get_object_from_path(full_path);
        result.parent_path = path_utils::get_parent_namespace_from_path(full_path);
        result.is_method = is_method;

        return result;
    }

    void function_definition::add_variable(variable_definition &var) {
        if (var.type_declaration.is_void()) {
            throw compiler_exception("Internal compiler error: type is null while adding variable");
        }

        var.offset = variables.empty() ? 0 : variables.back().get_offset_for_next(var.type_declaration);
        variables.push_back(var);
    }

    variable_definition * function_definition::find_variable(const cstring &name) {
        for (auto & variable : variables) {
            if (variable.is_visible && variable.name == name) {
                return &variable;
            }
        }

        return nullptr;
    }

    function_argument * function_definition::find_argument(const cstring &name) {
        for (auto & argument : arguments) {
            if (argument.name == name) {
                return &argument;
            }
        }

        return nullptr;
    }

    void function_definition::hide_variables_from(const size_t variable_index) {
        for (size_t index = variable_index; index < variables.size(); ++index) {
            variables[index].is_visible = false;
        }
    }
} // shade