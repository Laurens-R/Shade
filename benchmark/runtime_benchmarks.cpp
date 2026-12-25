//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <optional>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/compiler.hpp>
#include <runtime/program_checker.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/utils/cstring.hpp>

#include "emitted_program.hpp"
#include "runtime_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    /// The program prints a few lines, which must not end up between the results.
    template <typename type>
    static void print_nothing(type) {}

    static void measure_loading() {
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

    static void measure_running() {
        const auto program = compiler().compile_from_path(cstring(SHADE_TEST_PROGRAMS_FOLDER "/large_program.shade")).value();
        std::optional<runtime> owner;

        ankerl::nanobench::Bench bench;
        //a program can only run once, so each measurement is one run of a program that has just been loaded
        bench.title("runtime: running").unit("run").epochIterations(1);

        bench.setup([&owner, &program] {
            owner.emplace();
            owner->add_function<&print_nothing<int32_t>>("print");
            owner->add_function<&print_nothing<double>>("print");
            owner->add_function<&print_nothing<bool>>("print");
            owner->add_function<&print_nothing<char32_t>>("print");
            owner->add_function<&print_nothing<runtime_string>>("print");
            owner->load(program).value();
        }).run("large_program.shade", [&owner] {
            ankerl::nanobench::doNotOptimizeAway(owner->run().value());
            ankerl::nanobench::doNotOptimizeAway(owner->end().value());
        });
    }

    void run_runtime_benchmarks() {
        measure_loading();
        measure_running();
    }
} // shade::benchmarks
