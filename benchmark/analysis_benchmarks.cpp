//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <format>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/analysis/all_checks.hpp>
#include <compiler/frontend/analysis/analysis_context.hpp>
#include <compiler/frontend/analysis/code_analyzer.hpp>
#include <compiler/frontend/analysis/code_walker.hpp>
#include <compiler/frontend/analysis/flow_tracker.hpp>
#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>

#include "analysis_benchmarks.hpp"
#include "parsed_program.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    /// One walk is too short to be measured on its own.
    static constexpr size_t walks_per_measurement = 10;

    /// The name of a check, without its namespace.
    template <typename check_type>
    static std::string get_check_name() {
        const std::string_view function_name = std::source_location::current().function_name();
        const auto name_start = function_name.rfind("::") + 2;

        return std::string(function_name.substr(name_start, function_name.find_first_of(";]>", name_start) - name_start));
    }

    /// The same walk as in `code_analyzer`, for any list of checks. It does not change the program, so it can be repeated.
    template <typename check_list>
    static void walk_program(compile_context &program) {
        auto &structure = program.get_program_structure();
        analysis_context context(program);
        code_walker<check_list> walker(context);

        std::vector<module_definition *> modules = {structure.get_global_module()};
        modules.append_range(structure.get_modules());
        walker.walk_module_statements(modules);
        context.log_module_errors();

        for (const auto *const function : structure.get_functions()) {
            if (function->has_errors || function->ast == nullptr) {
                continue;
            }

            walker.walk_function(*function);
            //forgets the conversions without applying them
            context.apply_conversions(true);
        }

        walker.end_program();
    }

    static void measure_checks(parsed_program &program) {
        ankerl::nanobench::Bench bench;
        //the walk without checks is the baseline of 100%
        bench.title("analysis: checks").unit("line").batch(complete_source_line_count).relative(true).warmup(walks_per_measurement).minEpochIterations(walks_per_measurement);
        bench.run("walk without checks", [&program] { walk_program<std::tuple<>>(program.context); });

        [&bench, &program]<typename... check_types>(const std::tuple<check_types...> *) {
            (bench.run(get_check_name<check_types>(), [&program] { walk_program<std::tuple<check_types>>(program.context); }), ...);
        }(static_cast<const all_checks *>(nullptr));

        bench.run("all checks", [&program] { walk_program<all_checks>(program.context); });
    }

    static void measure_loops() {
        constexpr size_t function_count = 1000;
        ankerl::nanobench::Bench bench;
        //loops that are not nested are the baseline of 100%
        bench.title("analysis: nested loops, all checks").unit("function").batch(function_count).relative(true).warmup(walks_per_measurement).minEpochIterations(walks_per_measurement);

        for (const size_t depth : {1, 2, 4, 8}) {
            parsed_program program(source_generator::generate_loops(function_count, depth));
            bench.run(std::format("{} deep", depth), [&program] { walk_program<all_checks>(program.context); });
        }
    }

    static void measure_flow_tracker() {
        constexpr size_t fact_count = 64;
        const ast_node node;
        flow_tracker flow;

        ankerl::nanobench::Bench().title("analysis: flow tracker").unit("body").run("64 facts, a branch in a loop", [&flow, &node] {
            flow.start();
            static_cast<void>(flow.add_facts(fact_count));
            flow.begin_loop();
            flow.may_leave_loop();
            flow.begin_branches();

            for (size_t fact = 0; fact < fact_count; ++fact) {
                flow.set_fact(fact);
            }

            flow.end_branch();
            ankerl::nanobench::doNotOptimizeAway(flow.use_fact(0, node));
            flow.end_branches();
            flow.end_loop_body();
            ankerl::nanobench::doNotOptimizeAway(flow.end_loop());
        });
    }

    void run_analysis_benchmarks() {
        const auto source = source_generator::generate_program(complete_source_line_count);
        std::unique_ptr<parsed_program> program;

        //the analysis adds conversions to the AST, so each measurement needs a new program
        ankerl::nanobench::Bench().title("analysis").unit("line").batch(complete_source_line_count).epochIterations(1).setup([&source, &program] {
            program = std::make_unique<parsed_program>(source);
        }).run("complete code analysis", [&program] {
            code_analyzer(program->context).analyze();
        });

        program = std::make_unique<parsed_program>(source);
        measure_checks(*program);
        measure_loops();
        measure_flow_tracker();
    }
} // shade::benchmarks
