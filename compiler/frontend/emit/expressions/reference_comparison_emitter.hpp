//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_COMPARISON_EMITTER_HPP
#define SHADE_REFERENCE_COMPARISON_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `:==` and `!==`, which compare addresses.
    class reference_comparison_emitter {
        private:
            function_context &p_context;

            /// Two function values are the same if both of their addresses are.
            register_number emit_functions(const ast_node &node, bool is_equal);

        public:
            explicit reference_comparison_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_REFERENCE_COMPARISON_EMITTER_HPP
