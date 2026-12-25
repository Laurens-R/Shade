//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "command.hpp"

#include <exception>
#include <filesystem>
#include <format>
#include <iostream>

#include <compiler/compile_options.hpp>
#include <compiler/compiler.hpp>
#include <runtime/memory/memory_origin.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/standard_output.hpp>
#include <shared/utils/cstring.hpp>

#include "command_folder.hpp"
#include "print_functions.hpp"

namespace shade {
    namespace {
        constexpr std::string_view debug_option = "--debug";
        constexpr std::string_view lib_folder_name = "lib";
        constexpr std::string_view usage = "Usage: shade [--debug] <file>";

        constexpr int32_t get_number(const command_exit_code code) {
            return static_cast<int32_t>(code);
        }

        std::string describe(const diagnostic &error) {
            const auto file = error.file.to_std_string_view();
            const auto message = error.message.to_std_string_view();

            if (error.position.line == 0) {
                return std::format("{}: error: {}", file, message);
            }

            return std::format("{}:{}:{}: error: {}", file, error.position.line, error.position.column, message);
        }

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

    command::command(std::ostream &errors) : p_errors(errors) {
    }

    std::optional<command::command_arguments> command::read_arguments(std::span<const std::string_view> arguments) {
        const bool is_debug_build = !arguments.empty() && arguments.front() == debug_option;

        if (is_debug_build) {
            arguments = arguments.subspan(1);
        }

        if (arguments.size() != 1 || arguments.front().empty() || arguments.front().starts_with("--")) {
            return std::nullopt;
        }

        return command_arguments{.path = std::string(arguments.front()), .is_debug_build = is_debug_build};
    }

    int32_t command::run_file(const command_arguments &arguments) const {
        const auto folder = command_folder::get();
        const auto lib_folder = folder.empty() ? folder : folder / lib_folder_name;
        const auto program = compiler().compile_from_path(cstring(arguments.path), {.is_debug_build = arguments.is_debug_build, .import_folder = lib_folder});

        if (!program) {
            for (const auto &error : program.error()) {
                p_errors << describe(error) << '\n';
            }

            return get_number(command_exit_code::program_error);
        }

        runtime runtime;
        print_functions::add(runtime);
        runtime.add_library_folder(std::filesystem::absolute(std::filesystem::path(std::u8string(arguments.path.begin(), arguments.path.end()))).parent_path());

        if (const auto loaded = runtime.load(*program); !loaded) {
            for (const auto &error : loaded.error()) {
                p_errors << describe(arguments.path, error) << '\n';
            }

            return get_number(command_exit_code::program_error);
        }

        //a destructor can also write something, or end the program. The end gives the result of `run` again if that was not normal.
        (void) runtime.run();
        const auto exit_code = runtime.end();
        //what the program has written comes before the error
        std::cout.flush();

        if (!exit_code) {
            p_errors << exit_code.error().what() << '\n';

            return get_number(command_exit_code::program_error);
        }

        //empty in a release build
        for (const auto &origin : runtime.get_memory_origins()) {
            p_errors << describe(origin) << '\n';
        }

        return *exit_code;
    }

    int32_t command::run(const std::span<const std::string_view> arguments, std::ostream &errors) {
        standard_output::write_bytes_unchanged();
        const auto file = read_arguments(arguments);

        if (!file) {
            errors << usage << '\n';

            return get_number(command_exit_code::wrong_use);
        }

        try {
            return command(errors).run_file(*file);
        } catch (const std::exception &exception) {
            errors << exception.what() << '\n';

            return get_number(command_exit_code::internal_error);
        }
    }
} // shade
