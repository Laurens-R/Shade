//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_VARIABLE_DEFINTION_HPP
#define SHADE_VARIABLE_DEFINTION_HPP

#include <cstddef>
#include <memory>

#include "../../shared/utils/cstring.hpp"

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
    };
}

#endif //SHADE_VARIABLE_DEFINTION_HPP
