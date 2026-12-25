//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include <vendor/nanobench/nanobench.hpp>

#include <backend/external_target.hpp>
#include <backend/machine_code_generator.hpp>
#include <backend/runtime_function_table.hpp>
#include <runtime/memory/memory_functions.hpp>
#include <runtime/memory/memory_manager.hpp>
#include <runtime/text/text_functions.hpp>

#include "backend_benchmarks.hpp"
#include "emitted_program.hpp"
#include "program_kinds.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    /// The compiler adds functions of the host for each function type that the host can use.
    static bool call_nothing(void *, const uint64_t *, uint64_t *) {
        return true;
    }

    static void measure(ankerl::nanobench::Bench &bench, const std::string &name, const std::string &source) {
        const emitted_program program(source);
        //the code contains the addresses of all these functions, but nothing runs it
        memory_manager memory(nullptr);
        auto functions = memory_functions::create_table(memory);
        text_functions::add(functions);
        const std::vector<external_target> targets(program.bytecode.external_functions.size(), host_target{.call = &call_nothing, .context = nullptr});

        bench.batch(program.instruction_count).run(name, [&program, &targets, &functions] {
            ankerl::nanobench::doNotOptimizeAway(machine_code_generator::generate(program.bytecode, targets, nullptr, functions));
        });
    }

    static void measure_kinds() {
        ankerl::nanobench::Bench bench;
        //the mixed program is the baseline of 100%
        bench.title("backend").unit("instruction").relative(true);

        for (const auto &kind : get_program_kinds()) {
            measure(bench, std::string(kind.name), source_generator::generate_program(kind, kind_line_count));
        }
    }

    static void measure_function_sizes() {
        ankerl::nanobench::Bench bench;
        //the smallest functions are the baseline of 100%
        bench.title("backend: size of a function").unit("instruction").relative(true);

        for (const size_t statement_count : {5, 20, 80, 160}) {
            auto kind = get_large_functions_kind();
            kind.statement_count = statement_count;
            measure(bench, std::format("{} groups of statements", statement_count), source_generator::generate_program(kind, kind_line_count));
        }
    }

    static void measure_loops() {
        constexpr size_t function_count = 1000;
        ankerl::nanobench::Bench bench;
        //loops that are not nested are the baseline of 100%
        bench.title("backend: nested loops").unit("instruction").relative(true);

        for (const size_t depth : {1, 2, 4, 8}) {
            measure(bench, std::format("{} deep", depth), source_generator::generate_loops(function_count, depth));
        }
    }

    void run_backend_benchmarks() {
        measure_kinds();
        measure_function_sizes();
        measure_loops();
    }
} // shade::benchmarks
