//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "emitted_program.hpp"

#include <compiler/compiler.hpp>
#include <shared/utils/cstring.hpp>

namespace shade::benchmarks {
    emitted_program::emitted_program(const std::string_view source) : bytecode(compiler().compile_from_source(cstring(source)).value()) {
        for (const auto &function : bytecode.functions) {
            for (const auto &block : function.blocks) {
                instruction_count += block.instructions.size();
            }
        }
    }
} // shade::benchmarks
