//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_VARIABLE_DEFINTION_HPP
#define SHADE_VARIABLE_DEFINTION_HPP

#include <cstddef>
#include <memory>

#include "../../shared/utils/cstring.hpp"
#include "../compiler_exception.hpp"

#include "type_expression.hpp"

namespace shade {
    struct ast_node;

    struct variable_definition {
        cstring name = cstring::empty();
        type_expression type_declaration;
        size_t offset = 0;
        /// Whether the block in which the variable is declared has not ended yet. Only used while parsing.
        bool is_visible = true;
        /// Whether the field can only be used inside its struct.
        bool is_private = false;
        /// The default value of a field. Empty if there is none.
        std::shared_ptr<ast_node> variable_expression;

        /// The first offset after this variable at which a variable of the given type can be placed.
        [[nodiscard]] size_t get_offset_for_next(const type_expression &next_type) const;

        /// Adds a copy of a variable to a list of variables or fields, at the first offset after the last one that it can be placed at. Throws if it has no type.
        static void append_to(auto &variables, const variable_definition &variable) {
            if (variable.type_declaration.is_void()) {
                throw compiler_exception("Internal compiler error: type is null while adding variable");
            }

            variable_definition added_variable = variable;
            added_variable.offset = variables.empty() ? 0 : variables.back().get_offset_for_next(variable.type_declaration);
            variables.push_back(added_variable);
        }
    };
} // shade

#endif //SHADE_VARIABLE_DEFINTION_HPP
