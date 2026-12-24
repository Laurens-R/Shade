//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_FINAL_RELEASE_EMITTER_HPP
#define SHADE_FINAL_RELEASE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct released_value;
    struct source_position;
    struct type_expression;

    /// Emits the release of one value in the end function. A destructor that runs later can still use the variable, so nothing may stay in it that has been released. See /docs/compiler/code-generation/objects-and-ownership.md#variables-of-modules.
    class final_release_emitter {
        private:
            function_context &p_context;

            /// Releases everything that a value without a destructor owns, the last part first. Null is stored in each owner before that.
            void release_owners(const type_expression &type, register_number address, const source_position &position, bool is_zero_afterwards);

        public:
            explicit final_release_emitter(function_context &context);

            /// The address is that of the value, which is stored in the memory of the module variables.
            void emit(const released_value &value, register_number address);
    };
} // shade

#endif //SHADE_FINAL_RELEASE_EMITTER_HPP
