//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <optional>
#include <string>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <compiler/frontend/source/source_loader.hpp>
#include <shared/utils/cstring.hpp>

#include "large_definitions.hpp"
#include "parser_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    /// The time for each line must be the same for both sizes. See /docs/compiler/benchmarks.md#large-definitions.
    static void run_large_definition_benchmarks() {
        ankerl::nanobench::Bench bench;
        bench.title("second pass of a large definition").unit("line").epochIterations(1);

        for (const auto &definition : get_large_definitions()) {
            for (const size_t line_count : {small_definition_line_count, large_definition_line_count}) {
                const cstring source(source_generator::generate_large_definition(definition, line_count));
                compile_context lexer_context;
                const auto tokens = source_loader(lexer_context, {}).load_text(source).value();
                std::optional<compile_context> context;
                std::optional<parser> source_parser;

                bench.batch(line_count).setup([&tokens, &context, &source_parser] {
                    source_parser.reset();
                    context.emplace();
                    source_parser.emplace(*context, tokens);
                    source_parser->first_mapping_pass();
                }).run(std::string(definition.name) + ", " + std::to_string(line_count) + " lines", [&source_parser] {
                    source_parser->second_parsing_pass();
                });
            }
        }
    }

    void run_parser_benchmarks() {
        const cstring source(source_generator::generate_program(complete_source_line_count));
        compile_context lexer_context;
        const auto tokens = source_loader(lexer_context, {}).load_text(source).value();

        //the second pass adds its definitions to the context, so each measurement needs a new one
        std::optional<compile_context> context;
        std::optional<parser> source_parser;
        const auto start = [&tokens, &context, &source_parser] {
            source_parser.reset();
            context.emplace();
            source_parser.emplace(*context, tokens);
        };

        ankerl::nanobench::Bench bench;
        bench.title("parser").unit("line").batch(complete_source_line_count).epochIterations(1);

        bench.setup(start).run("first pass", [&source_parser] {
            source_parser->first_mapping_pass();
        });

        bench.setup([&start, &source_parser] {
            start();
            source_parser->first_mapping_pass();
        }).run("second pass", [&source_parser] {
            source_parser->second_parsing_pass();
        });

        run_large_definition_benchmarks();
    }
} // shade::benchmarks
