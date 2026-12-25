//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INITIALIZER_LIST_EMITTER_HPP
#define SHADE_INITIALIZER_LIST_EMITTER_HPP

#include <functional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct source_position;
    struct type_expression;
    struct variable_definition;

    /// Emits a struct value from a list with fields, such as `point { x = 1 }`.
    class initializer_list_emitter {
        private:
            function_context &p_context;

        public:
            explicit initializer_list_emitter(function_context &context);

            /// Only writes the fields that are in the list. The other ones have no value yet. Also for the captured variables of a lambda.
            void emit_written_fields(const ast_node &node, const type_expression &type, register_number address, const std::function<void(const variable_definition &, const source_position &)> &after_field = {});

            /// The fields in the list come first, in the order of the source. The other ones then get their default value.
            /// `after_field` runs directly after each field got its value. It can be empty.
            void emit(const ast_node &node, const type_expression &type, register_number address, const std::function<void(const variable_definition &, const source_position &)> &after_field = {});
    };
} // shade

#endif //SHADE_INITIALIZER_LIST_EMITTER_HPP
