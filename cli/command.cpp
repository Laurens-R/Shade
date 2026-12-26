//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "command.hpp"

#include <exception>
#include <filesystem>
#include <format>
#include <iostream>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler.hpp>
#include <runtime/memory/memory_origin.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/standard_output.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/utils/cstring.hpp>

#include "argument_parser.hpp"
#include "command_exit_code.hpp"
#include "command_folder.hpp"
#include "command_path.hpp"
#include "dump_writer.hpp"
#include "print_functions.hpp"

namespace shade {
    namespace {
        constexpr std::string_view lib_folder_name = "lib";

        constexpr int32_t get_number(const command_exit_code code) {
            return static_cast<int32_t>(code);
        }

        /// The kind is `error` or `warning`.
        std::string describe(const diagnostic &diagnostic, const std::string_view kind) {
            const auto &position = diagnostic.position;
            std::string place = diagnostic.file.to_std_string();

            if (position.line != 0) {
                place += std::format(":{}", position.line);
            }

            if (position.column != 0) {
                place += std::format(":{}", position.column);
            }

            return std::format("{}: {}: {}", place, kind, diagnostic.message.to_std_string_view());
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

    bool command::write_dump(const std::string &path, const std::string_view text) const {
        const bool is_written = dump_writer::write(path, text);

        if (!is_written) {
            p_errors << path << ": error: The file cannot be written.\n";
        }

        return is_written;
    }

    std::optional<bytecode_program> command::compile_file(const command_arguments &arguments, compiler &compiler) const {
        const auto folder = command_folder::get();
        const auto lib_folder = folder.empty() ? folder : folder / lib_folder_name;
        auto program = compiler.compile_from_path(cstring(arguments.path), {.is_debug_build = arguments.is_debug_build, .import_folder = lib_folder, .keeps_ast_text = arguments.ast_path.has_value()});

        for (const auto &error : compiler.get_errors()) {
            p_errors << describe(error, "error") << '\n';
        }

        for (const auto &warning : compiler.get_warnings()) {
            p_errors << describe(warning, "warning") << '\n';
        }

        return program;
    }

    int32_t command::dump_file(const command_arguments &arguments) const {
        compiler compiler;
        const auto program = compile_file(arguments, compiler);
        bool is_successful = program.has_value();

        //the AST also exists if there are errors in it
        if (const auto &ast_text = compiler.get_ast_text(); arguments.ast_path && ast_text) {
            is_successful = write_dump(*arguments.ast_path, *ast_text) && is_successful;
        }

        if (arguments.bytecode_path && program) {
            is_successful = write_dump(*arguments.bytecode_path, bytecode_printer::print(*program)) && is_successful;
        }

        return is_successful ? 0 : get_number(command_exit_code::program_error);
    }

    int32_t command::run_file(const command_arguments &arguments) const {
        std::optional<bytecode_program> program;

        {
            //everything that is known about the source is released before the program runs
            compiler compiler;
            program = compile_file(arguments, compiler);
        }

        if (!program) {
            return get_number(command_exit_code::program_error);
        }

        runtime runtime;
        print_functions::add(runtime);
        runtime.add_library_folder(std::filesystem::absolute(get_command_path(arguments.path)).parent_path());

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
        const auto parsed_arguments = argument_parser::parse(arguments);

        if (!parsed_arguments) {
            errors << parsed_arguments.error() << '\n' << argument_parser::usage << '\n';

            return get_number(command_exit_code::wrong_use);
        }

        try {
            const command command(errors);

            return parsed_arguments->has_dump() ? command.dump_file(*parsed_arguments) : command.run_file(*parsed_arguments);
        } catch (const std::exception &exception) {
            errors << exception.what() << '\n';

            return get_number(command_exit_code::internal_error);
        }
    }
} // shade
