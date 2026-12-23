//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/compiler.hpp>
#include <shared/utils/cstring.hpp>

#include "compiler_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_compiler_benchmarks() {
        ankerl::nanobench::Bench bench;
        bench.title("compiler: lexer, parser and code analysis").unit("line").relative(true);

        for (const size_t line_count : {complete_source_line_count / 10, complete_source_line_count}) {
            const std::string text = source_generator::generate_program(line_count);
            const cstring source(text);

            //the last module makes the source a little longer than requested
            bench.batch(std::ranges::count(text, '\n')).run(std::format("{} lines", line_count), [&source] {
                compiler().compile_from_source(source);
            });
        }
    }
} // shade::benchmarks
