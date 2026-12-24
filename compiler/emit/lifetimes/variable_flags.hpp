//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_VARIABLE_FLAGS_HPP
#define SHADE_VARIABLE_FLAGS_HPP

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../ast/variable_identity.hpp"
#include "../storage_place.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Remembers at runtime whether a variable has a value that must be released, if that depends on the path. See /docs/compiler/code-generation/objects-and-ownership.md#flags.
    class variable_flags {
        private:
            struct variable_flag {
                variable_identity variable;
                slot_number slot;
            };

            function_context &p_context;
            /// The variables that are moved somewhere in the function.
            std::vector<variable_identity> p_moved_variables;
            std::vector<variable_flag> p_flags;

            void find_moves(const ast_node &node);

            /// Remembers the variable if the value is one, or the variables in the branches of a `? :`.
            void add_moved_value(const ast_node &value);

        public:
            explicit variable_flags(function_context &context);

            /// Must be done with the statements of the function before any code is emitted, because a flag already gets its value at the declaration.
            void find_moves(std::span<const ast_node *const> statements);

            /// Gives the variable a flag with this value.
            void add(const variable_identity &variable, bool has_value);

            /// For a new variable or parameter that has its value. It only gets a flag if it can be moved, and if its type needs one: an owner is null after a move, and a variable of a module has its zero value if there is one.
            void add_variable(const variable_identity &variable, const type_expression &type);

            /// Gives a flag to something that is not a variable. It has no value yet.
            slot_number add_slot();

            /// The place of the flag of a variable, if it has one.
            [[nodiscard]] std::optional<storage_place> find_place(const variable_identity &variable) const;

            void set(const storage_place &place, bool has_value);
            /// Does nothing if the variable has no flag.
            void set(const variable_identity &variable, bool has_value);

            /// Emits code that only runs if the flag is `true`. Without a flag, it always runs.
            void emit_if_set(const std::optional<storage_place> &place, const std::function<void()> &emit_code);
            /// The same for the flag of a variable.
            void emit_if_set(const variable_identity &variable, const std::function<void()> &emit_code);
    };
} // shade

#endif //SHADE_VARIABLE_FLAGS_HPP
