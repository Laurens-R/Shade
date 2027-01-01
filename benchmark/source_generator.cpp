//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    static size_t count_lines(const std::string_view text) {
        return static_cast<size_t>(std::ranges::count(text, '\n'));
    }

    static void replace_all(std::string &text, const std::string_view searched_text, const std::string_view replacement) {
        for (size_t index = text.find(searched_text); index != std::string::npos; index = text.find(searched_text, index + replacement.length())) {
            text.replace(index, searched_text.length(), replacement);
        }
    }

    static void append_loop(std::string &source, const size_t remaining_depth) {
        source += "while (i < n) { i += 1; if (i == 5) { continue; } total += i * 2; ";

        if (remaining_depth > 1) {
            append_loop(source, remaining_depth - 1);
        }

        source += "}\n";
    }

    static std::string create_statements(const program_kind &kind) {
        constexpr size_t index_count = 8;
        std::string statements;

        for (size_t number = 0; number < kind.statement_count; ++number) {
            std::string text(kind.statement_template);
            replace_all(text, "#index", std::to_string(number % index_count));
            replace_all(text, "#", std::to_string(number));
            statements += text;
        }

        return statements;
    }

    std::string source_generator::generate_program(const program_kind &kind, const size_t line_count) {
        const std::string statements = create_statements(kind);
        std::string source;
        std::string calls;
        size_t current_line_count = 0;

        for (size_t number = 0; current_line_count < line_count; ++number) {
            std::string module(kind.module_template);
            replace_all(module, "$BODY", statements);
            replace_all(module, "$CALL", number == 0 ? "1" : "part_" + std::to_string(number - 1) + "::run(size - 1)");
            replace_all(module, "$", std::to_string(number));
            current_line_count += count_lines(module);
            source += module;
            //without a use, the optimizer would remove everything in the module
            calls += std::format("part_{}::run(1);\n", number);
        }

        return source + calls;
    }

    std::string source_generator::generate_program(const size_t line_count) {
        return generate_program(get_program_kinds().front(), line_count);
    }

    std::string source_generator::generate_large_definition(const large_definition &definition, const size_t line_count) {
        std::string source = std::string(definition.begin) + std::string(definition.first_part);

        for (size_t number = 1, current_line_count = count_lines(source); current_line_count < line_count; ++number) {
            std::string part(definition.part);
            replace_all(part, "$PREVIOUS", std::to_string(number - 1));
            replace_all(part, "$", std::to_string(number));
            current_line_count += count_lines(part);
            source += part;
        }

        return source + std::string(definition.end);
    }

    std::string source_generator::generate_loops(const size_t function_count, const size_t depth) {
        constexpr size_t loop_count = 8;
        std::string source;

        for (size_t number = 0; number < function_count; ++number) {
            source += "func loops_" + std::to_string(number) + "(i32 n) -> i32 { i32 i = 0; i32 total = 0;\n";

            for (size_t index = 0; index < loop_count / depth; ++index) {
                append_loop(source, depth);
            }

            source += "return total; }\n";
        }

        return source;
    }
} // shade::benchmarks
