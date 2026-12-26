//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/analysis/code_analyzer.hpp>
#include <runtime/runtime.hpp>

#include "compiler_benchmarks.hpp"
#include "emitted_program.hpp"
#include "parsed_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    static void analyze(const std::string &source) {
        parsed_program program(source);
        code_analyzer(program.context).analyze();
    }

    template <bool is_optimized>
    static void compile(const std::string &source) {
        ankerl::nanobench::doNotOptimizeAway(emitted_program(source, is_optimized));
    }

    template <bool is_optimized>
    static void compile_and_load(const std::string &source) {
        const emitted_program program(source, is_optimized);
        runtime owner;
        ankerl::nanobench::doNotOptimizeAway(owner.load(program.bytecode));
    }

    /// The last module makes a source a little longer than requested.
    static size_t count_lines(const std::string &source) {
        return static_cast<size_t>(std::ranges::count(source, '\n'));
    }

    static void measure_sizes(const std::string &title, void (*const run_steps)(const std::string &)) {
        ankerl::nanobench::Bench bench;
        bench.title(title).unit("line").relative(true);

        for (const size_t line_count : {complete_source_line_count / 10, complete_source_line_count}) {
            const auto source = source_generator::generate_program(line_count);
            bench.batch(count_lines(source)).run(std::format("{} lines", line_count), [&source, run_steps] { run_steps(source); });
        }
    }

    static void measure_kinds(const std::string &title, void (*const run_steps)(const std::string &)) {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%
        bench.title(title).unit("line").relative(true);

        for (const auto &kind : get_program_kinds()) {
            const auto source = source_generator::generate_program(kind, kind_line_count);
            bench.batch(count_lines(source)).run(std::string(kind.name), [&source, run_steps] { run_steps(source); });
        }
    }

    void run_compiler_benchmarks() {
        measure_sizes("compiler: lexer, parser and code analysis", analyze);
        measure_sizes("compiler: from source to bytecode", compile<false>);
        measure_sizes("compiler: from source to bytecode, optimized", compile<true>);
        measure_sizes("compiler: from source to a program that can run", compile_and_load<false>);
        measure_sizes("compiler: from source to a program that can run, optimized", compile_and_load<true>);
        measure_kinds("compiler: from source to a program that can run", compile_and_load<false>);
        measure_kinds("compiler: from source to a program that can run, optimized", compile_and_load<true>);
    }
} // shade::benchmarks
