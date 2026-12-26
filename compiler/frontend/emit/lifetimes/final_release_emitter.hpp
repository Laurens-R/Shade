//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_FINAL_RELEASE_EMITTER_HPP
#define SHADE_FINAL_RELEASE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct released_value;
    struct source_position;
    struct type_expression;
    struct variable_definition;

    /// Emits the release of one value in the end function. A destructor that runs later can still use the variable, so nothing may stay in it that has been released. See /docs/compiler/code-generation/objects-and-ownership.md#variables-of-modules.
    class final_release_emitter {
        private:
            function_context &p_context;

            /// Whether nothing has to release the zero value of this type: everything that it owns is null, and its texts are known during compilation.
            static bool has_known_zero_value(const type_expression &type);
            static bool has_known_zero_value(const variable_definition &field);
            /// The same for the default value of a field.
            static bool is_known(const ast_node &value, const type_expression &type);

            /// Releases everything that a value without a destructor owns, the last part first. Null is stored in each owner before that.
            void release_owners(const type_expression &type, register_number address, const source_position &position, bool is_zero_afterwards);

        public:
            explicit final_release_emitter(function_context &context);

            /// The address is that of the value, which is stored in the memory of the module variables.
            void emit(const released_value &value, register_number address);
    };
} // shade

#endif //SHADE_FINAL_RELEASE_EMITTER_HPP
