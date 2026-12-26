//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REMAINING_MACRO_CALL_HPP
#define SHADE_REMAINING_MACRO_CALL_HPP

#include <string>

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    enum class remaining_call_reason {
        /// The macro can call itself through a lambda that is called where it is written, which the code analysis does not report.
        calls_itself,
        function_too_large,
        program_too_large,
        /// All macros in the function together have more than `maximum_macro_slots_size`.
        too_much_stack_for_macros,
        /// All slots of the function together would be more than `maximum_replacing_stack_size`.
        too_much_stack_for_function
    };

    /// A call of a macro that could not be replaced by its code. See /docs/compiler/optimizer.md#macros.
    struct remaining_macro_call {
        bytecode_position position;
        /// The full name of the macro.
        std::string name;
        remaining_call_reason reason = remaining_call_reason::calls_itself;
    };
} // shade

#endif //SHADE_REMAINING_MACRO_CALL_HPP
