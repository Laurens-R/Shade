//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_LAMBDA_EMITTER_HPP
#define SHADE_LAMBDA_EMITTER_HPP

#include <functional>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../meta/source_position.hpp"
#include "../emitted_function.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Creates a lambda: the struct with its captured variables, at the place where it exists long enough. See /docs/compiler/code-generation/functions-as-values.md#creating-a-lambda.
    class lambda_emitter {
        private:
            function_context &p_context;

            /// Runs when the captured variables have been calculated, and there is no memory for the lambda yet. Can be empty.
            std::function<void()> p_emit_before;

            /// The place of the assignment operator, if there is one. An error for the temporary place of the captured variables belongs to it.
            std::optional<source_position> p_assignment;

            /// Makes the struct in a block of the memory manager. The code around it must give it an owner.
            register_number emit_owned_object(const ast_node &node, const type_expression &type);

        public:
            /// Only a lambda with an owner uses `emit_before`: its code runs between the captured variables and the request for memory, such as the release of the lambda that this one replaces.
            explicit lambda_emitter(function_context &context, std::function<void()> emit_before = {}, const std::optional<source_position> &assignment = std::nullopt);

            /// Makes the struct, and gives its address. That is all that a call needs if it is known which lambda it calls. With an owner, the struct has its own memory, and otherwise it exists until the end of the block.
            register_number emit_object(const ast_node &node, bool has_owner = false);

            /// The function value.
            emitted_function emit(const ast_node &node, bool has_owner);
    };
} // shade

#endif //SHADE_LAMBDA_EMITTER_HPP
