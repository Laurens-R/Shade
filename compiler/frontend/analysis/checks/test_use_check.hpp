//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_USE_CHECK_HPP
#define SHADE_TEST_USE_CHECK_HPP

#include <array>

#include "../../ast/ast_node.hpp"

namespace shade {
    class analysis_context;

    /// Only the command runs a test, so the source cannot call it or use it as a value. See /docs/language/attributes.md#tests.
    class test_use_check {
        private:
            analysis_context &p_context;

        public:
            static constexpr std::array node_types = {ast_node_types::function_call};

            explicit test_use_check(analysis_context &context);

            void on_node(const ast_node &node);
    };
} // shade

#endif //SHADE_TEST_USE_CHECK_HPP
