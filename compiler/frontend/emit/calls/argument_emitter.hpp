//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ARGUMENT_EMITTER_HPP
#define SHADE_ARGUMENT_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/c_value_type.hpp>

#include "argument_handler.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct function_definition;
    struct type_expression;

    /// Emits the arguments of a call. See /docs/compiler/code-generation/structs-and-references.md#calls.
    class argument_emitter {
        private:
            function_context &p_context;

            /// The same as `emit_value` for a parameter of C, which only gets the address of a `ref`, fixed array or text. C does not release anything, so the statement keeps every text that the value uses. The last argument tells whether a later argument can replace such a text.
            void emit_for_c(const ast_node &node, const type_expression &type, std::vector<register_number> &registers, bool can_be_replaced);
            /// A struct with strings, as a copy that C can change without an effect on what is released.
            void emit_struct_with_texts_for_c(const ast_node &node, const type_expression &type, std::vector<register_number> &registers, bool can_be_replaced);
            /// The type of an argument for `...`, which has no parameter.
            static type_expression get_variable_type(const ast_node &node);

        public:
            explicit argument_emitter(function_context &context);

            /// The registers for one value that goes to a parameter, or that is returned in registers. A struct or fixed array goes to a place of its own first.
            void emit_value(const ast_node &node, const type_expression &type, std::vector<register_number> &registers, const argument_handler &after_argument = {});

            /// Adds the arguments in the order of the parameters. One that is left out gets its default value. Returns what C receives for the arguments of `...`.
            std::vector<c_value_type> emit(const ast_node &call, const function_definition &function, std::vector<register_number> &registers, const argument_handler &after_argument = {});

            /// The same for the call of a value, of which the type only has the types of the parameters.
            void emit(const ast_node &call, const std::vector<type_expression> &parameter_types, std::vector<register_number> &registers);

            /// Adds the default value of every parameter.
            void emit_defaults(const function_definition &function, std::vector<register_number> &registers);
    };
} // shade

#endif //SHADE_ARGUMENT_EMITTER_HPP
