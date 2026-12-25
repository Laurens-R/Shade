//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_FUNCTION_VALUE_CALL_EMITTER_HPP
#define SHADE_FUNCTION_VALUE_CALL_EMITTER_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../emitted_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the call of a function value, such as `f(1)` or `items[i](5)`, or of a lambda that is called immediately. See /docs/compiler/code-generation/functions-as-values.md#calls.
    class function_value_call_emitter {
        private:
            function_context &p_context;

        public:
            explicit function_value_call_emitter(function_context &context);

            /// The result as the function gives it. A struct or fixed array is stored at the address, which only such a call has.
            emitted_value emit(const ast_node &node, std::optional<register_number> result_address);
    };
} // shade

#endif //SHADE_FUNCTION_VALUE_CALL_EMITTER_HPP
