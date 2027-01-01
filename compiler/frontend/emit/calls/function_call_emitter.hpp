//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_CALL_EMITTER_HPP
#define SHADE_FUNCTION_CALL_EMITTER_HPP

#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/c_value_type.hpp>

#include "../emitted_value.hpp"
#include "argument_handler.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits a call to a function, method, constructor or function value. See /docs/compiler/code-generation/structs-and-references.md#calls.
    class function_call_emitter {
        private:
            function_context &p_context;

            std::vector<register_number> write_call(const ast_node &node, const std::vector<register_number> &arguments, const std::vector<c_value_type> &variable_types);

        public:
            explicit function_call_emitter(function_context &context);

            /// Whether the node creates a struct with a constructor.
            static bool is_constructor_call(const ast_node &node);

            /// The result as the function gives it, so a reference is not followed. A struct or fixed array is stored at the address, or in a temporary place if there is none.
            emitted_value emit(const ast_node &node, std::optional<register_number> result_address = std::nullopt);

            /// For `new`, which calculates the arguments before the object has an address.
            std::vector<register_number> emit_constructor_arguments(const ast_node &node, const argument_handler &after_argument);
            /// The arguments are those of `emit_constructor_arguments`.
            void call_constructor(const ast_node &node, register_number address, const std::vector<register_number> &arguments);
    };
} // shade

#endif //SHADE_FUNCTION_CALL_EMITTER_HPP
