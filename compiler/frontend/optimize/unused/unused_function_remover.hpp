//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_UNUSED_FUNCTION_REMOVER_HPP
#define SHADE_UNUSED_FUNCTION_REMOVER_HPP

#include <shared/bytecode/bytecode_program.hpp>

#include "needed_parts.hpp"

namespace shade {
    /// Removes the functions that nothing can call. See /docs/compiler/optimizer.md#7-functions-without-a-use.
    class unused_function_remover {
        private:
            /// The host cannot create a struct that the program does not exchange with it, also if Shade still uses one of its functions.
            static void clear_descriptions(bytecode_program &program, const needed_parts &parts);

        public:
            /// Finds everything that the program needs, from the functions that are needed from the start.
            [[nodiscard]] static needed_parts find_needed_parts(const bytecode_program &program);

            static void run(bytecode_program &program);
    };
} // shade

#endif //SHADE_UNUSED_FUNCTION_REMOVER_HPP
