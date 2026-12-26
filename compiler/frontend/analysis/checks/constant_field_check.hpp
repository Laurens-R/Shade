//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONSTANT_FIELD_CHECK_HPP
#define SHADE_CONSTANT_FIELD_CHECK_HPP

#include <cstddef>

#include "../flow_tracker.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct ast_node;
    struct function_definition;

    /// A constructor can give a value to a `const` field at most once. See /docs/language/structs.md#fields-in-a-constructor.
    class constant_field_check {
        private:
            analysis_context &p_context;
            /// Empty if the current function is not a constructor.
            const function_definition *p_constructor = nullptr;
            /// The facts have the order of the fields.
            size_t p_first_fact = 0;

            void report(const ast_node &node) const;

        public:
            explicit constant_field_check(analysis_context &context);

            void on_function_start(const function_definition &function);
            void on_variable_use(const variable_use &use);
            void on_remembered_use(const remembered_use &use);
    };
} // shade

#endif //SHADE_CONSTANT_FIELD_CHECK_HPP
