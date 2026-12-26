//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALL_ARGUMENT_CHECK_HPP
#define SHADE_CALL_ARGUMENT_CHECK_HPP

#include <array>

#include "../../ast/ast_node.hpp"

namespace shade {
    class analysis_context;

    /// A call needs an argument for every parameter without a default value, and no other ones. See /docs/language/functions.md#default-values.
    class call_argument_check {
        private:
            analysis_context &p_context;

        public:
            static constexpr std::array node_types = {ast_node_types::function_call};

            explicit call_argument_check(analysis_context &context);

            void on_node(const ast_node &node);
    };
} // shade

#endif //SHADE_CALL_ARGUMENT_CHECK_HPP
