//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_END_FUNCTION_EMITTER_HPP
#define SHADE_END_FUNCTION_EMITTER_HPP

#include <string_view>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>

#include "released_value.hpp"

namespace shade {
    struct program_context;

    /// Makes the function that releases the variables of modules, and the new values that these refer to. See /docs/compiler/code-generation/objects-and-ownership.md#variables-of-modules.
    class end_function_emitter {
        public:
            static constexpr std::string_view function_name = "release variables of modules";

            /// The values are in the order in which the start function gives them a value. Without any, the program gets no end function.
            static void emit(bytecode_program &program, const program_context &program_parts, std::vector<released_value> values);
    };
} // shade

#endif //SHADE_END_FUNCTION_EMITTER_HPP
