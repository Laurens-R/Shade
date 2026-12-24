//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MODULE_VARIABLE_STATES_HPP
#define SHADE_MODULE_VARIABLE_STATES_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    struct variable_definition;
    struct variable_identity;

    /// Remembers which variables of modules are used in functions, because that can happen before their declaration has run.
    /// See /docs/compiler/code-generation/structs-and-references.md#variables-of-modules.
    class module_variable_states {
        private:
            bytecode_program &p_program;
            std::unordered_map<const variable_definition *, variable_number> p_states;
            std::unordered_set<const variable_definition *> p_used_variables;

        public:
            explicit module_variable_states(bytecode_program &program);

            /// The definition of a variable that belongs to a module itself. `nullptr` for every other one, such as a variable in a block of a module-level statement.
            [[nodiscard]] static const variable_definition *find_definition(const variable_identity &variable);

            /// Adds memory to the program that no variable in the source has. It exists until the program ends, and every byte is 0 at the start.
            variable_number add_memory(const std::string &name, size_t size, size_t alignment);

            /// The `bool` that tells whether the variable has its value. Adds it to the program if that is needed.
            variable_number get_state(const variable_definition &variable);

            /// Empty if no function needs to know it.
            [[nodiscard]] std::optional<variable_number> find_state(const variable_definition &variable) const;

            /// The same `bool` for a variable that no function uses. It is only there because a move leaves such a variable without a value.
            [[nodiscard]] std::optional<variable_number> find_flag(const variable_definition &variable) const;

            void mark_used(const variable_definition &variable);
            [[nodiscard]] bool is_used(const variable_definition &variable) const;
    };
} // shade

#endif //SHADE_MODULE_VARIABLE_STATES_HPP
