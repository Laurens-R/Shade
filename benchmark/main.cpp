//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <print>
#include <span>
#include <string_view>

#include "analysis_benchmarks.hpp"
#include "ast_benchmarks.hpp"
#include "backend_benchmarks.hpp"
#include "bytecode_benchmarks.hpp"
#include "compiler_benchmarks.hpp"
#include "emit_benchmarks.hpp"
#include "lexer_benchmarks.hpp"
#include "meta_benchmarks.hpp"
#include "optimize_benchmarks.hpp"
#include "parser_benchmarks.hpp"
#include "runtime_benchmarks.hpp"

namespace {
    struct benchmark_domain {
        std::string_view name;
        void (*run)();
    };

    constexpr std::array domains = {
        benchmark_domain{"lexer", shade::benchmarks::run_lexer_benchmarks},
        benchmark_domain{"parser", shade::benchmarks::run_parser_benchmarks},
        benchmark_domain{"ast", shade::benchmarks::run_ast_benchmarks},
        benchmark_domain{"meta", shade::benchmarks::run_meta_benchmarks},
        benchmark_domain{"analysis", shade::benchmarks::run_analysis_benchmarks},
        benchmark_domain{"emit", shade::benchmarks::run_emit_benchmarks},
        benchmark_domain{"optimize", shade::benchmarks::run_optimize_benchmarks},
        benchmark_domain{"bytecode", shade::benchmarks::run_bytecode_benchmarks},
        benchmark_domain{"backend", shade::benchmarks::run_backend_benchmarks},
        benchmark_domain{"runtime", shade::benchmarks::run_runtime_benchmarks},
        benchmark_domain{"compiler", shade::benchmarks::run_compiler_benchmarks}
    };
}

/// The arguments are the names of the domains to measure. Without any, all of them are measured.
int main(const int argument_count, const char *const *const arguments) {
    const std::span names(arguments + 1, static_cast<size_t>(argument_count - 1));

    for (const std::string_view name : names) {
        if (!std::ranges::contains(domains, name, &benchmark_domain::name)) {
            std::println(stderr, "There are no benchmarks with the name `{}`.", name);
            return 1;
        }
    }

    for (const auto &domain : domains) {
        if (names.empty() || std::ranges::contains(names, domain.name, [](const char *const name) { return std::string_view(name); })) {
            domain.run();
        }
    }

    return 0;
}
