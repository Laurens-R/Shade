//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LITERAL_EMITTER_HPP
#define SHADE_LITERAL_EMITTER_HPP

#include <cstdint>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the value of a number, character or `bool` literal, and of a `sizeof`. See /docs/compiler/code-generation/translation.md#expressions.
    class literal_emitter {
        private:
            function_context &p_context;

            static uint64_t get_integer_value(const ast_node &node);
            /// An integer literal can have a floating-point type as well. The result is already rounded if the type is an `f32`.
            static double get_floating_point_value(const ast_node &node, bytecode_type type);

        public:
            explicit literal_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_LITERAL_EMITTER_HPP
