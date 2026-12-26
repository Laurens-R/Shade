//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>

#include <vendor/nanobench/nanobench.hpp>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/source/source_loader.hpp>
#include <shared/utils/cstring.hpp>

#include "lexer_benchmarks.hpp"
#include "source_generator.hpp"

namespace shade::benchmarks {
    namespace {
        constexpr size_t file_count = 100;

        /// Writes the same number of lines, divided over many files, and a main file that imports them all.
        void write_files(const std::filesystem::path &folder) {
            const auto source = source_generator::generate_program(complete_source_line_count / file_count);
            std::filesystem::create_directories(folder);
            std::ofstream main_file(folder / "main.shade", std::ios::binary);

            for (size_t index = 0; index < file_count; ++index) {
                std::ofstream(folder / std::format("{}.shade", index), std::ios::binary) << source;
                main_file << std::format("import \"{}.shade\";\n", index);
            }
        }
    }

    void run_lexer_benchmarks() {
        const cstring source(source_generator::generate_program(complete_source_line_count));
        const auto folder = std::filesystem::temp_directory_path() / "shade_benchmark_files";
        write_files(folder);
        const cstring main_file((folder / "main.shade").string());
        ankerl::nanobench::Bench bench;
        bench.title("lexer").unit("line").batch(complete_source_line_count);

        bench.run("load a text", [&source] {
            compile_context context;
            ankerl::nanobench::doNotOptimizeAway(source_loader(context, {}).load_text(source));
        });
        bench.run("load 100 files", [&main_file] {
            compile_context context;
            ankerl::nanobench::doNotOptimizeAway(source_loader(context, {}).load_file(main_file));
        });

        std::filesystem::remove_all(folder);
    }
} // shade::benchmarks
