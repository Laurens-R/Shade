//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MOVED_VARIABLE_CHECK_HPP
#define SHADE_MOVED_VARIABLE_CHECK_HPP

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <vector>

#include "../../ast/variable_identity.hpp"
#include "../flow_tracker.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct ast_node;
    struct function_definition;
    struct module_definition;

    /// A variable that may have been moved cannot be used until it gets a new value. See /docs/language/types/references.md#moving.
    class moved_variable_check {
        private:
            analysis_context &p_context;
            size_t p_first_parameter_fact = 0;
            size_t p_first_local_fact = 0;
            /// The first fact of each module. Empty in a function, because a variable of a module then gets its zero value.
            std::unordered_map<const module_definition *, size_t> p_first_module_facts;

            /// Empty for a variable that other code can still use after it was moved.
            [[nodiscard]] std::optional<size_t> find_fact(const variable_identity &variable) const;

            void report(const ast_node &node) const;

        public:
            explicit moved_variable_check(analysis_context &context);

            void on_module_statements_start(const std::vector<module_definition *> &modules);
            void on_function_start(const function_definition &function);
            void on_variable_use(const variable_use &use);
            void on_moved_target_part(const ast_node &node);
            void on_remembered_use(const remembered_use &use);
    };
} // shade

#endif //SHADE_MOVED_VARIABLE_CHECK_HPP
