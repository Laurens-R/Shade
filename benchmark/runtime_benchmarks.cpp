//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <vendor/nanobench/nanobench.hpp>

#include <runtime/program_checker.hpp>
#include <runtime/runtime.hpp>

#include "emitted_program.hpp"
#include "runtime_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_runtime_benchmarks() {
        const emitted_program program(source_generator::generate_program(complete_source_line_count));

        ankerl::nanobench::Bench bench;
        //loading contains the checks, so these are a part of it
        bench.title("runtime: loading").unit("instruction").batch(program.instruction_count).relative(true);

        bench.run("load", [&program] {
            runtime owner;
            ankerl::nanobench::doNotOptimizeAway(owner.load(program.bytecode));
        });

        bench.run("only the checks", [&program] {
            ankerl::nanobench::doNotOptimizeAway(program_checker::find_errors(program.bytecode));
        });
    }
} // shade::benchmarks
