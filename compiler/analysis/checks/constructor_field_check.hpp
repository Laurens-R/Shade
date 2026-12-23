//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONSTRUCTOR_FIELD_CHECK_HPP
#define SHADE_CONSTRUCTOR_FIELD_CHECK_HPP

#include <cstddef>
#include <string>

#include "../../meta/source_position.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct ast_node;
    struct function_definition;

    /// A constructor must assign a field without a zero value before it uses that field, and before it ends. See /docs/language/structs.md#fields-in-a-constructor.
    class constructor_field_check {
        private:
            analysis_context &p_context;
            /// Empty if the current function is not a constructor.
            const function_definition *p_constructor = nullptr;
            /// The facts have the order of the fields. A fact is only ever set at the start, so a loop cannot set it for the next pass.
            size_t p_first_fact = 0;

            /// The names of the fields that may have no value here, separated by `, `. Their facts are cleared, because one problem gives one error.
            [[nodiscard]] std::string take_missing_fields();

        public:
            explicit constructor_field_check(analysis_context &context);

            void on_function_start(const function_definition &function);
            void on_function_exit(const function_definition &function, const source_position &position);
            void on_variable_use(const variable_use &use);
            void on_this_use(const ast_node &node);
    };
} // shade

#endif //SHADE_CONSTRUCTOR_FIELD_CHECK_HPP
