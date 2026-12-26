//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STORED_VALUE_EMITTER_HPP
#define SHADE_STORED_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the value of a variable, field or element. For a reference, that is the value that it refers to.
    class stored_value_emitter {
        private:
            function_context &p_context;

        public:
            explicit stored_value_emitter(function_context &context);

            /// For a struct or fixed array, the result is its address.
            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_STORED_VALUE_EMITTER_HPP
