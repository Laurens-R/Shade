//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/analysis/code_analyzer.hpp>
#include <compiler/emit/bytecode_emitter.hpp>

#include "emit_benchmarks.hpp"
#include "emitted_program.hpp"
#include "parsed_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_emit_benchmarks() {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%
        bench.title("emit").unit("instruction").relative(true).minEpochIterations(5);

        for (const auto &kind : get_program_kinds()) {
            const auto source = source_generator::generate_program(kind, kind_line_count);
            const size_t instruction_count = emitted_program(source).instruction_count;
            parsed_program program(source);
            code_analyzer(program.context).analyze();

            //the emitter does not change the program, so it can be repeated
            bench.batch(instruction_count).run(std::string(kind.name), [&program] {
                ankerl::nanobench::doNotOptimizeAway(bytecode_emitter::emit(program.context.get_program_structure()));
            });
        }
    }
} // shade::benchmarks
