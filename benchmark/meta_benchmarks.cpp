//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <vector>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "meta_benchmarks.hpp"
#include "parsed_program.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    void run_meta_benchmarks() {
        parsed_program program(source_generator::generate_program(complete_source_line_count));
        auto &structure = program.context.get_program_structure();
        std::vector<cstring> function_paths;
        std::vector<cstring> type_paths;

        for (const auto *const function : structure.get_functions()) {
            function_paths.push_back(function->full_path);
        }

        for (const auto *const type : structure.get_types()) {
            type_paths.push_back(type->full_path);
        }

        ankerl::nanobench::Bench bench;
        bench.title("meta").unit("lookup");

        bench.batch(function_paths.size()).run("function by full path", [&structure, &function_paths] {
            for (const auto &path : function_paths) {
                ankerl::nanobench::doNotOptimizeAway(structure.get_function_definition(path));
            }
        });

        bench.batch(type_paths.size()).run("types by full path", [&structure, &type_paths] {
            for (const auto &path : type_paths) {
                ankerl::nanobench::doNotOptimizeAway(structure.get_type_definitions(path).data());
            }
        });

        const cstring type_name("point");
        const cstring module_path("part_0");

        bench.batch(1).run("type by name in a module", [&structure, &type_name, &module_path] {
            ankerl::nanobench::doNotOptimizeAway(structure.find_type_definition(type_name, module_path));
        });
    }
} // shade::benchmarks
