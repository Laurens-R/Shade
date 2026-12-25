//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/analysis/code_analyzer.hpp>
#include <compiler/compiler.hpp>
#include <runtime/runtime.hpp>
#include <shared/utils/cstring.hpp>

#include "compiler_benchmarks.hpp"
#include "parsed_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    static void analyze(const std::string &source) {
        parsed_program program(source);
        code_analyzer(program.context).analyze();
    }

    static void compile(const std::string &source) {
        ankerl::nanobench::doNotOptimizeAway(compiler().compile_from_source(cstring(source)));
    }

    static void compile_and_load(const std::string &source) {
        const auto program = compiler().compile_from_source(cstring(source));
        runtime owner;
        ankerl::nanobench::doNotOptimizeAway(owner.load(*program));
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

    static void measure_kinds() {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%
        bench.title("compiler: from source to a program that can run").unit("line").relative(true);

        for (const auto &kind : get_program_kinds()) {
            const auto source = source_generator::generate_program(kind, kind_line_count);
            bench.batch(count_lines(source)).run(std::string(kind.name), [&source] { compile_and_load(source); });
        }
    }

    void run_compiler_benchmarks() {
        measure_sizes("compiler: lexer, parser and code analysis", analyze);
        measure_sizes("compiler: from source to bytecode", compile);
        measure_sizes("compiler: from source to a program that can run", compile_and_load);
        measure_kinds();
    }
} // shade::benchmarks
