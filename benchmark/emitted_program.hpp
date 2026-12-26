//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_EMITTED_PROGRAM_HPP
#define SHADE_EMITTED_PROGRAM_HPP

#include <cstddef>
#include <string_view>

#include <shared/bytecode/bytecode_program.hpp>

namespace shade::benchmarks {
    /// Source code of which the bytecode has been made.
    struct emitted_program {
        bytecode_program bytecode;
        /// The instructions of all functions together, always before the optimizer. The time for each of them can therefore be compared with and without it.
        size_t instruction_count = 0;

        /// The source must have no errors.
        explicit emitted_program(std::string_view source, bool is_optimized = false);
    };
} // shade::benchmarks

#endif //SHADE_EMITTED_PROGRAM_HPP
