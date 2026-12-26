//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "emitted_program.hpp"

#include <compiler/frontend/analysis/code_analyzer.hpp>
#include <compiler/frontend/emit/bytecode_emitter.hpp>
#include <compiler/frontend/optimize/bytecode_optimizer.hpp>

#include "parsed_program.hpp"

namespace shade::benchmarks {
    emitted_program::emitted_program(const std::string_view source, const bool is_optimized) {
        parsed_program program(source);
        code_analyzer(program.context).analyze();
        bytecode = bytecode_emitter::emit(program.context);

        for (const auto &function : bytecode.functions) {
            for (const auto &block : function.blocks) {
                instruction_count += block.instructions.size();
            }
        }

        if (is_optimized) {
            bytecode_optimizer::optimize(bytecode);
        }
    }
} // shade::benchmarks
