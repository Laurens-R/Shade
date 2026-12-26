//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_METHOD_CALL_EMITTER_HPP
#define SHADE_METHOD_CALL_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits what a call to a method needs besides its arguments.
    class method_call_emitter {
        private:
            function_context &p_context;

        public:
            explicit method_call_emitter(function_context &context);

            /// The address that becomes `this`. Without a value before the name, it is the one of the current method.
            register_number emit_this(const ast_node &call);
    };
} // shade

#endif //SHADE_METHOD_CALL_EMITTER_HPP
