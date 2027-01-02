//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_MOVED_VALUE_REPLACER_HPP
#define SHADE_MOVED_VALUE_REPLACER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../../ast/variable_identity.hpp"
#include "../../meta/source_position.hpp"
#include "../temporary_places.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits a `<-` for a struct or fixed array that exists already. Not for a type that needs a release without containing a fixed array: see `value_replacer`.
    /// An array that is moved from a variable, field or element is never copied completely to the stack.
    /// See /docs/compiler/code-generation/objects-and-ownership.md#moving-directly.
    class moved_value_replacer {
        private:
            /// Where the value comes from.
            struct moved_source {
                /// The place in the source code that the calls to constructors belong to.
                source_position position;
                /// Whether each part that is moved gets its zero value. Otherwise, nobody uses the source afterwards.
                bool leaves_zero_value = false;
            };

            /// A part of the value, with its place in the target and in the source.
            struct moved_part {
                register_number target;
                register_number source;
                /// The default value of a field, if it has one. That is what a move leaves behind.
                const ast_node *default_value = nullptr;
            };

            function_context &p_context;
            /// The variable that gets the value. It can have a flag, because its old value was moved.
            variable_identity p_variable;
            /// The place in the source code that the release of the old value belongs to.
            source_position p_position;
            bool p_is_target_in_variable;
            temporary_places p_temporaries;

            /// Whether the release of the old value could also free the object that contains the new one, or the one that contains the target. The new value is then moved completely before anything is released.
            [[nodiscard]] bool can_lose_value(const ast_node &value, const type_expression &type) const;

            /// Whether nobody can see in which order the parts are moved, so that they need no temporary place.
            [[nodiscard]] bool is_moved_at_once(const type_expression &type, const moved_source &source, const moved_part &part) const;

            /// Whether the parts of this value can only be replaced together, because it has a constructor, a destructor or a default value itself.
            [[nodiscard]] static bool is_indivisible(const type_expression &type, const moved_source &source, const moved_part &part);

            void leave_behind(const type_expression &type, const moved_source &source, const moved_part &part);

            /// Stores a value from a temporary place in the target.
            void store(const type_expression &type, register_number target, register_number new_value, bool has_old_value);

            /// For the value after the `<-`, or one of its branches.
            void move_value(const ast_node &value, const type_expression &type, register_number address, bool has_old_value);
            void move_part(const type_expression &type, const moved_source &source, const moved_part &part);
            void move_at_once(const type_expression &type, const moved_source &source, const moved_part &part);
            void move_through_temporary(const type_expression &type, const moved_source &source, const moved_part &part);
            void move_elements(const type_expression &type, const moved_source &source, const moved_part &part);
            void move_fields(const type_expression &type, const moved_source &source, const moved_part &part);

        public:
            /// The variable is the one that gets the value, if it can have a flag. The last argument is that of `place_emitter::is_in_variable` for the target.
            moved_value_replacer(function_context &context, const variable_identity &variable, const source_position &position, bool is_target_in_variable);

            /// The value is the one after the `<-`, and the address that of the target. Does not change the flag of the target.
            void emit(const ast_node &value, const type_expression &type, register_number address, bool has_old_value);
    };
} // shade

#endif //SHADE_MOVED_VALUE_REPLACER_HPP
