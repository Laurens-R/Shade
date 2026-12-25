//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_EMITTER_HPP
#define SHADE_REFERENCE_EMITTER_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits the address that a reference gets. See /docs/compiler/code-generation/structs-and-references.md#references.
    class reference_emitter {
        private:
            function_context &p_context;

            register_number emit_conditional(const ast_node &node, size_t level, bool is_pointer, bool has_owner);

            /// Whether the result of a `? :` is a new value, and a branch is something that exists already, or `null`. A reference to the result must not refer to that branch itself.
            static bool has_copied_branch(const ast_node &node);
            register_number emit_copied_value(const ast_node &node);

            /// For a value that is an address itself, or that is stored somewhere.
            register_number emit_existing(const ast_node &node, size_t level);

            /// For `new`, or a call that returns an object with an owner. Without a new owner, the statement releases the object.
            register_number emit_new_object(const ast_node &node, bool has_owner);

            /// For the number, string or array in `ptr(...)`, or a literal.
            register_number emit_raw_address(const ast_node &value);

        public:
            explicit reference_emitter(function_context &context);

            /// The address of the value. The level is the number of `ptr` that the target has, or 1 for a `ref`. It tells whether the address in a `ptr` is meant, or that of the `ptr` itself. A new object is released at the end of the statement, unless the target becomes its owner.
            register_number emit_address(const ast_node &node, size_t level, bool is_pointer, bool has_owner = false);

            /// The registers for a target with this type: the address, and also the size for a `ref`, or the length for a `T[]`.
            std::vector<register_number> emit(const ast_node &node, const type_expression &target);

            /// The size in a `ref` with this type. Not for a `T[]`, of which the length is a part of the value.
            register_number emit_size(const type_expression &reference);
    };
} // shade

#endif //SHADE_REFERENCE_EMITTER_HPP
