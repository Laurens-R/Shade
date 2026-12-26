//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "optimize_benchmarks.hpp"

#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/optimize/bytecode_optimizer.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "emitted_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_optimize_benchmarks() {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%. The optimizer changes the program, so each measurement is one run on a new copy.
        bench.title("optimizer").unit("instruction").relative(true).epochs(21).epochIterations(1);

        for (const auto &kind : get_program_kinds()) {
            const emitted_program program(source_generator::generate_program(kind, kind_line_count));
            bytecode_program copy;

            bench.batch(program.instruction_count).setup([&copy, &program] {
                copy = program.bytecode;
            }).run(std::string(kind.name), [&copy] {
                bytecode_optimizer::optimize(copy);
                ankerl::nanobench::doNotOptimizeAway(copy);
            });
        }
    }
} // shade::benchmarks
