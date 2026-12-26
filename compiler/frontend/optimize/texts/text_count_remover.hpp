//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TEXT_COUNT_REMOVER_HPP
#define SHADE_TEXT_COUNT_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// Removes a "share a text" and a "release a text" that have no effect together. See /docs/compiler/optimizer.md#5-counting-of-texts.
    class text_count_remover {
        public:
            /// The program tells which functions count texts.
            static void run(const bytecode_program &program, bytecode_function &function);
    };
} // shade

#endif //SHADE_TEXT_COUNT_REMOVER_HPP
