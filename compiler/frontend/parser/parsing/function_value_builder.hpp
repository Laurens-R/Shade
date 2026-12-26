//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_FUNCTION_VALUE_BUILDER_HPP
#define SHADE_FUNCTION_VALUE_BUILDER_HPP

#include <cstddef>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"

namespace shade {
    /// Makes the function around an external function that is used as a value, because the address of an external function cannot be one. See /docs/compiler/code-generation/functions-as-values.md#external-functions.
    class function_value_builder {
        private:
            /// The parameters of the external function, without what only matters for a call by its name.
            static std::vector<function_argument> create_parameters(const function_definition &external_function);
            /// The value that is passed to the external function: the parameter with this index, which is moved if the external function releases it.
            static ast_node create_argument(function_definition &value_function, size_t index, const language_token &token);
            /// The only statement of the body: a call of the external function, with a `return` if it has a result.
            static ast_node create_statement(function_definition &value_function, function_definition &external_function, const language_token &token);

        public:
            /// Returns the function around the external function, which is made when it is needed first. The types in the signature must be known.
            static function_definition &get_value_function(function_definition &external_function, const std::vector<language_token> &tokens, compile_context &context);
    };
} // shade

#endif //SHADE_FUNCTION_VALUE_BUILDER_HPP
