//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PLACE_EMITTER_HPP
#define SHADE_PLACE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Gives the address of a value. See /docs/compiler/code-generation/structs-and-references.md#places.
    class place_emitter {
        private:
            function_context &p_context;

            /// The address in a reference, which is null if it refers to nothing. The check belongs to the use of the value.
            register_number emit_target(const ast_node &node);

        public:
            explicit place_emitter(function_context &context);

            /// Whether the node is a variable, field, element or `this`, so that it has a place of its own.
            static bool is_stored(const ast_node &node);

            /// Whether the place belongs to a variable itself, and not to an object or array that something owns. The variable then exists longer than any statement that uses the place.
            static bool is_in_variable(const ast_node &node);

            /// The type of the complete object or variable that the place is a part of. For an element of a `T[]`, it is that of the element, because the array itself can be a part of any type.
            [[nodiscard]] type_expression get_container_type(const ast_node &node) const;

            /// The address of the value itself. For a reference, that is the value that it refers to. A value without a place gets a temporary one.
            register_number emit(const ast_node &node);

            /// The address of the variable, field or element itself, also if it is a reference.
            register_number emit_storage(const ast_node &node);
    };
} // shade

#endif //SHADE_PLACE_EMITTER_HPP
