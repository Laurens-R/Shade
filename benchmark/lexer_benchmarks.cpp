//
// Created by Laurens Ruijtenberg on 23/12/2026.
//


#include <vendor/nanobench/nanobench.hpp>

#include <compiler/compile_context.hpp>
#include <compiler/lexer/lexer.hpp>
#include <shared/utils/cstring.hpp>

#include "lexer_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_lexer_benchmarks() {
        const cstring source(source_generator::generate_program(complete_source_line_count));

        ankerl::nanobench::Bench().title("lexer").unit("line").batch(complete_source_line_count).run("tokenize", [&source] {
            compile_context context;
            ankerl::nanobench::doNotOptimizeAway(lexer(source, context).tokenize());
        });
    }
} // shade::benchmarks
