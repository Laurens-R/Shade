//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <shared/bytecode/bytecode_verifier.hpp>

#include "bytecode_benchmarks.hpp"
#include "emitted_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_bytecode_benchmarks() {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%
        bench.title("bytecode: verifier").unit("instruction").relative(true);

        for (const auto &kind : get_program_kinds()) {
            const emitted_program program(source_generator::generate_program(kind, kind_line_count));

            bench.batch(program.instruction_count).run(std::string(kind.name), [&program] {
                for (const auto &function : program.bytecode.functions) {
                    ankerl::nanobench::doNotOptimizeAway(bytecode_verifier::find_error(program.bytecode, function));
                }
            });
        }
    }
} // shade::benchmarks
