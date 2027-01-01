//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

#include <vendor/nanobench/nanobench.hpp>

#include <runtime/program_checker.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "emitted_program.hpp"
#include "repeated_programs.hpp"
#include "runtime_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    /// The program prints a few lines, which must not end up between the results.
    template <typename type>
    static void print_nothing(type) {}

    static void add_print_functions(runtime &owner) {
        owner.add_function<&print_nothing<int32_t>>("print");
        owner.add_function<&print_nothing<double>>("print");
        owner.add_function<&print_nothing<bool>>("print");
        owner.add_function<&print_nothing<char32_t>>("print");
        owner.add_function<&print_nothing<runtime_string>>("print");
    }

    using host_functions = void (*)(runtime &);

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

    static void measure_running(ankerl::nanobench::Bench &bench, const std::string &name, const std::string_view source, const host_functions add_functions, const bool is_optimized) {
        const emitted_program program(source, is_optimized);
        std::optional<runtime> owner;

        bench.setup([&owner, &program, add_functions] {
            owner.emplace();

            if (add_functions != nullptr) {
                add_functions(*owner);
            }

            owner->load(program.bytecode).value();
        }).run(std::format("{}{}", name, is_optimized ? ", optimized" : ""), [&owner] {
            ankerl::nanobench::doNotOptimizeAway(owner->run().value());
            ankerl::nanobench::doNotOptimizeAway(owner->end().value());
        });
    }

    /// Each program without the optimizer is the baseline of 100% for the same one with it.
    static void measure_running(const std::string &name, const std::string_view source, const host_functions add_functions) {
        ankerl::nanobench::Bench bench;
        //a program can only run once, so each measurement is one run of a program that has just been loaded
        bench.title("runtime: running").unit("run").relative(true).epochs(51).epochIterations(1);

        for (const bool is_optimized : {false, true}) {
            measure_running(bench, name, source, add_functions, is_optimized);
        }
    }

    void run_runtime_benchmarks() {
        measure_loading();

        std::ifstream file(SHADE_TEST_PROGRAMS_FOLDER "/large_program.shade", std::ios::binary);
        measure_running("large_program.shade", std::string(std::istreambuf_iterator(file), {}), add_print_functions);

        for (const auto &program : repeated_programs) {
            //a result that nothing reads would be removed, with the calculation
            measure_running(std::string(program.name), std::string(program.source) + "\n@preserve\nfunc get_result() -> i64 { return i64(result); }", nullptr);
        }
    }
} // shade::benchmarks
