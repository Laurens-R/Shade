//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_MOVED_VALUE_EMITTER_HPP
#define SHADE_MOVED_VALUE_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits the value after `<-`, and what is left behind in the variable, field or element that it comes from. A new value is the same as without `<-`.
    /// See /docs/compiler/code-generation/objects-and-ownership.md#moving.
    class moved_value_emitter {
        private:
            function_context &p_context;

            /// Whether the compiler has added this conversion, so that the value in it is the one that is moved. In `i64 a <- i64(b);`, `b` is only used.
            static bool is_automatic_conversion(const ast_node &node);

        public:
            explicit moved_value_emitter(function_context &context);

            /// Whether the value has a place that can be left without it.
            static bool is_moved_from_place(const ast_node &node);

            /// The address of the variable, field or element itself that is moved.
            register_number emit_source(const ast_node &node, const type_expression &type);

            /// Whether other code can still use the variable, field or element, so that it gets its zero value.
            [[nodiscard]] bool leaves_zero_value(const ast_node &node) const;

            /// The address is that of the variable, field or element itself. Its value must have been read before, unless no zero value is left behind.
            void leave_behind(const ast_node &node, register_number address);

            /// Writes the value to memory that has no value yet.
            void emit(const ast_node &node, const type_expression &type, register_number address);

            /// The registers of a value that is not stored in memory.
            std::vector<register_number> emit_registers(const ast_node &node, const type_expression &type);

            /// The address in an `owned ref`, which owns nothing afterwards.
            register_number emit_owned_address(const ast_node &node);
    };
} // shade

#endif //SHADE_MOVED_VALUE_EMITTER_HPP
