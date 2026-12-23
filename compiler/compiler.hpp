//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_PIPELINE_H
#define SHADE_PIPELINE_H

#include <expected>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/utils/cstring.hpp>

#include "compile_context.hpp"
#include "compile_options.hpp"

namespace shade {
    class compiler {
        public:
            /// Returns the bytecode of the program, or the errors in the source. Throws a `compiler_exception` for a part of the language that is not supported yet.
            std::expected<bytecode_program, std::vector<diagnostic>> compile_from_source(const cstring &source, const compile_options &options = {});

            std::expected<bytecode_program, std::vector<diagnostic>> compile_from_path(const cstring &source_path, const compile_options &options = {});
    };
} // shade

#endif //SHADE_PIPELINE_H
