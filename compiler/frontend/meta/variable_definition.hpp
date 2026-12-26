//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_VARIABLE_DEFINTION_HPP
#define SHADE_VARIABLE_DEFINTION_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include "../../../shared/utils/cstring.hpp"
#include "../compiler_exception.hpp"

#include "attribute_instance.hpp"
#include "layout_state.hpp"
#include "source_position.hpp"
#include "type_expression.hpp"

namespace shade {
    struct ast_node;
    struct module_definition;

    struct variable_definition {
        cstring name = cstring::empty();
        type_expression type_declaration;
        /// The position of the name. Line 0 for a field that is not in the source.
        source_position name_position;
        /// The attributes before the declaration, in the order of the source. Always empty for a local variable.
        std::vector<attribute_instance> attributes;
        size_t offset = 0;
        /// The place in the list of variables or fields that contains it.
        size_t index = 0;
        /// Whether the block in which the variable is declared has not ended yet. Only used while parsing.
        bool is_visible = true;
        /// Whether the field can only be used inside its struct, or the variable of a module inside that module.
        bool is_private = false;
        /// For a variable in `variables` of a module: whether it was declared in a block of a module-level statement, so that it only exists there.
        bool is_in_block = false;
        /// Whether an error has been logged for the declaration, including the initial or default value.
        bool has_errors = false;
        /// Whether the variable is declared with `var`. Its type is unknown until its initial value has been parsed, and stays so after an error, or if it depends on a generic parameter.
        bool is_type_inferred = false;
        /// For a field of a lambda: whether it is a reference to a captured variable that is not a reference itself, so that `:=` and `<-` cannot change it. See /docs/compiler/parser/lambdas.md#types-of-the-fields.
        bool refers_to_plain_variable = false;
        /// The first token after the declaration. A local variable or a variable of a module has no value yet before it, so its own initial value cannot use it, and for a variable of a module, neither can an earlier module-level statement.
        size_t declaration_end_token_index = 0;
        /// The module that the variable belongs to. Empty for a local variable or a field.
        module_definition *related_module = nullptr;
        /// The default value of a field, or the initial value of a constant. Empty for every other variable. See /docs/compiler/parser/constants.md#what-is-stored.
        std::shared_ptr<ast_node> variable_expression;
        /// Whether it is known if a local variable or a variable of a module is a constant: `in_progress` while the initial value of a constant of a module is parsed.
        layout_state constant_state = layout_state::unknown;

        /// Whether the value is known during compilation. See /docs/language/variables.md#constants.
        [[nodiscard]] bool is_constant() const;

        /// Whether the value is known as soon as the generic arguments are. See /docs/compiler/parser/constants.md#generic-code.
        [[nodiscard]] bool is_generic_constant() const;

        /// The first offset after this variable at which a variable of the given type can be placed.
        [[nodiscard]] size_t get_offset_for_next(const type_expression &next_type) const;

        /// Ends a block: the variables in the list from the given index on are no longer visible.
        static void hide_from(auto &variables, const size_t variable_index) {
            for (size_t index = variable_index; index < variables.size(); ++index) {
                variables[index].is_visible = false;
            }
        }

        /// Places a variable in the list at the first offset after the one before it. Must be done again if the type of either one changes.
        static void set_offset(auto &variables, const size_t variable_index) {
            auto &variable = variables[variable_index];
            variable.offset = variable_index == 0 ? 0 : variables[variable_index - 1].get_offset_for_next(variable.type_declaration);
        }

        /// Adds a copy of a variable to a list of variables or fields, at the first offset after the last one that it can be placed at. Throws if it has no type, unless that is because the type is invalid.
        static void append_to(auto &variables, const variable_definition &variable) {
            if (variable.type_declaration.is_void() && variable.type_declaration.is_valid) {
                throw compiler_exception("Internal compiler error: type is null while adding variable");
            }

            variables.push_back(variable);
            variables.back().index = variables.size() - 1;
            set_offset(variables, variables.size() - 1);
        }
    };
} // shade

#endif //SHADE_VARIABLE_DEFINTION_HPP
