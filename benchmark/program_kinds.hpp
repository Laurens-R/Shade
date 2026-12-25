//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_PROGRAM_KINDS_HPP
#define SHADE_PROGRAM_KINDS_HPP

#include <cstddef>
#include <span>
#include <string_view>

namespace shade::benchmarks {
    /// The text of a program that consists of one kind of code. See /docs/compiler/benchmarks.md#kinds-of-programs.
    struct program_kind {
        std::string_view name;
        /// `$` is the number of the module, `$CALL` a call to the module before it, and `$BODY` the place of the statements. Every module has a function `run(i32) -> i64`.
        std::string_view module_template;
        /// Is repeated in the place of `$BODY`. `#` is the number of the repetition, and `#index` a number below 8.
        std::string_view statement_template{};
        size_t statement_count = 0;
    };

    /// All kinds. The first one is the mixed program, with the content of the complete source.
    [[nodiscard]] std::span<const program_kind> get_program_kinds();

    /// The kind of which the size of the functions can be changed, with `statement_count`.
    [[nodiscard]] program_kind get_large_functions_kind();
} // shade::benchmarks

#endif //SHADE_PROGRAM_KINDS_HPP
