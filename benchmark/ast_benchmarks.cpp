//
// Created by Laurens Ruijtenberg on 23/12/2026.
//


#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>

#include "ast_benchmarks.hpp"
#include "parsed_program.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_ast_benchmarks() {
        parsed_program program(source_generator::generate_program(complete_source_line_count));

        ankerl::nanobench::Bench().title("ast").unit("line").batch(complete_source_line_count).run("deep copy of all functions", [&program] {
            for (const auto *const function : program.context.get_program_structure().get_functions()) {
                if (function->ast == nullptr) {
                    continue;
                }

                for (const auto &node : *function->ast) {
                    ankerl::nanobench::doNotOptimizeAway(node.create_deep_copy());
                }
            }
        });
    }
} // shade::benchmarks
