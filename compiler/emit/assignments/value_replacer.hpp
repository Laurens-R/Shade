//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_VALUE_REPLACER_HPP
#define SHADE_VALUE_REPLACER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    class temporary_places;
    struct ast_node;
    struct source_position;
    struct type_expression;
    struct variable_identity;

    /// Emits an assignment to something that can have a value that must be released, in the right order. See /docs/compiler/code-generation/objects-and-ownership.md#replacing-a-value.
    class value_replacer {
        private:
            /// Where an owner is that gets another object.
            enum class owner_place {
                /// Only this function can use it.
                local_variable,
                /// Other code can use it too, but it always exists: a variable of a module, or a part of any variable.
                variable,
                /// It is in an object or array that a destructor or constructor can release.
                object,
                /// It is in an object or array that the old object of the owner can own itself, so that its release is enough.
                owned_object
            };

            function_context &p_context;

            /// Where the target of an assignment is, which is an owner of this type.
            [[nodiscard]] owner_place get_owner_place(const ast_node &target, const type_expression &type) const;

            /// Whether a destructor of the old object, or a constructor for the new one, runs before the owner gets the new one. That code can give the owner another object, or release what contains the owner.
            [[nodiscard]] bool runs_other_code(const ast_node &value, const type_expression &type) const;

            /// Gives an owner another object, or none.
            void replace_object(const ast_node &value, const type_expression &type, register_number address, owner_place place, const source_position &position);

            /// Lets the runtime remember whether the memory with the address is released. Returns the slot for `check_target`.
            slot_number watch_target(register_number address, const source_position &position);

            /// A runtime error if that has happened.
            void check_target(slot_number watched_place, const source_position &position);

            /// Stores the new object in the owner. If the owner can have got another one after the old one was released, that one is released.
            void store_object(const type_expression &type, register_number address, const std::vector<register_number> &registers, bool can_have_object, const source_position &position);

            /// Whether a `T[n]` gets the elements of a `T[]`, and a destructor of the old ones could see that.
            [[nodiscard]] static bool swaps_elements(const ast_node &assignment, const type_expression &type);

            /// Whether the assignment moves a value with a fixed array in it.
            [[nodiscard]] static bool moves_array(const ast_node &assignment, const type_expression &type);

            void replace_value(const ast_node &assignment, const type_expression &type);

            /// Writes the value of an assignment or declaration to memory that has no value yet.
            void emit_new_value(const ast_node &assignment, const type_expression &type, register_number address);

        public:
            explicit value_replacer(function_context &context);

            /// The assignment is a `=`, `:=` or `<-` that changes a value or an owner.
            void emit(const ast_node &assignment);

            /// For the declaration of a variable of a module, if a function can already have given it a value.
            void emit_declaration(const ast_node &declaration, register_number address);

            /// Moves a new value from a temporary place to a target that already has a value, and releases the old one, unless the flag of the variable says that it was moved.
            /// If the release runs a destructor, the new value is stored first, and the old one is released in another place, which is one of the temporary places.
            void store_value(const type_expression &type, register_number address, register_number new_value, temporary_places &temporaries, const variable_identity &variable, const source_position &position);

            /// Releases the object or array of the owner at this address. Stores null first, so that a destructor can never find the object that it belongs to.
            void release_object(const type_expression &type, register_number address, const source_position &position);
    };
} // shade

#endif //SHADE_VALUE_REPLACER_HPP
