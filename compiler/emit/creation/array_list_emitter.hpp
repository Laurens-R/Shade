//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ARRAY_LIST_EMITTER_HPP
#define SHADE_ARRAY_LIST_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits a fixed array from a list with its elements, such as `{ 1, 2, 3 }`.
    class array_list_emitter {
        private:
            function_context &p_context;

        public:
            explicit array_list_emitter(function_context &context);

            void emit(const ast_node &node, const type_expression &type, register_number address);
    };
} // shade

#endif //SHADE_ARRAY_LIST_EMITTER_HPP
