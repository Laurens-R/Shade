//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "program_runner.hpp"

#include <filesystem>
#include <format>
#include <iostream>

#include <lib/std/native/standard_library.hpp>
#include <runtime/memory/memory_origin.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>

#include "command_exit_code.hpp"
#include "command_path.hpp"

namespace shade {
    namespace {
        std::string describe(const std::string &path, const load_error &error) {
            if (error.path.empty()) {
                return std::format("{}: error: {}", path, error.text);
            }

            return std::format("{}: error: `{}`: {}", path, error.path, error.text);
        }

        std::string describe(const memory_origin &origin) {
            return std::format("{}:{}: {} not released.", origin.file, origin.line, origin.block_count == 1 ? "1 block was" : std::format("{} blocks were", origin.block_count));
        }
    }

    int32_t program_runner::run(const std::string &path, const load_function &load, std::ostream &errors) {
        runtime runtime;
        standard_library::add(runtime);
        runtime.add_library_folder(std::filesystem::absolute(get_command_path(path)).parent_path());

        if (const auto loaded = load(runtime); !loaded) {
            for (const auto &error : loaded.error()) {
                errors << describe(path, error) << '\n';
            }

            return get_number(command_exit_code::program_error);
        }

        //a destructor can also write something, or end the program. The end gives the result of `run` again if that was not normal.
        (void) runtime.run();
        const auto exit_code = runtime.end();
        //what the program has written comes before the error
        std::cout.flush();

        if (!exit_code) {
            errors << exit_code.error().what() << '\n';

            return get_number(command_exit_code::program_error);
        }

        //empty in a release build
        for (const auto &origin : runtime.get_memory_origins()) {
            errors << describe(origin) << '\n';
        }

        return *exit_code;
    }
} // shade
