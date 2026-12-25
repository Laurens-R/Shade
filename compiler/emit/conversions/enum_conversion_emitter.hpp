//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ENUM_CONVERSION_EMITTER_HPP
#define SHADE_ENUM_CONVERSION_EMITTER_HPP

#include <cstdint>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct language_token;
    struct type_definition;
    struct type_expression;

    /// Checks that a number is the value of a name of an enum. See /docs/compiler/code-generation/structs-and-references.md#enums.
    class enum_conversion_emitter {
        private:
            function_context &p_context;

            /// Values that follow each other without a gap.
            struct value_range {
                uint64_t lowest;
                uint64_t highest;
            };

            static std::vector<value_range> get_ranges(const type_definition &type);
            register_number is_in_range(register_number value, const value_range &range);

        public:
            explicit enum_conversion_emitter(function_context &context);

            /// Whether the conversion can give a value without a name.
            static bool needs_check(const type_expression &from, const type_expression &to);

            void check(register_number value, const type_definition &type, const language_token &token);
            /// The same for a function that is not in the source. The error has the position that the builder has now.
            void check(register_number value, const type_definition &type);
    };
} // shade

#endif //SHADE_ENUM_CONVERSION_EMITTER_HPP
