//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "command.hpp"

#include <exception>
#include <filesystem>
#include <format>
#include <system_error>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler.hpp>
#include <runtime/runtime.hpp>
#include <runtime/standard_output.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/runtime/command_exit_code.hpp>
#include <shared/runtime/command_path.hpp>
#include <shared/runtime/executable_path.hpp>
#include <shared/runtime/program_runner.hpp>
#include <shared/utils/cstring.hpp>

#include "argument_parser.hpp"
#include "command_folder.hpp"
#include "dump_writer.hpp"
#include "executable_builder.hpp"

namespace shade {
    namespace {
        constexpr std::string_view lib_folder_name = "lib";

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
    }

    command::command(std::ostream &errors) : p_errors(errors) {
    }

    void command::write_error(const std::string &path, const std::string_view text) const {
        p_errors << path << ": error: " << text << '\n';
    }

    bool command::write_file(const std::string &path, const std::string_view contents) const {
        const bool is_written = dump_writer::write(path, contents);

        if (!is_written) {
            write_error(path, dump_writer::error_text);
        }

        return is_written;
    }

    bool command::write_executable(const std::string &path, const std::span<const std::byte> bytecode) const {
        const auto built = executable_builder::build(executable_path::get(), get_command_path(path), bytecode);

        if (!built) {
            write_error(path, built.error());
        }

        return built.has_value();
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

    int32_t command::write_output(const command_arguments &arguments) const {
        compiler compiler;
        const auto program = compile_file(arguments, compiler);
        bool is_successful = program.has_value();

        //the AST also exists if there are errors in it
        if (const auto &ast_text = compiler.get_ast_text(); arguments.ast_path && ast_text) {
            is_successful = write_file(*arguments.ast_path, *ast_text) && is_successful;
        }

        if (arguments.bytecode_path && program) {
            is_successful = write_file(*arguments.bytecode_path, bytecode_printer::print(*program)) && is_successful;
        }

        if (program && (arguments.bytecode_file_path || arguments.executable_path)) {
            const auto bytecode = bytecode_file::write(*program);

            if (arguments.bytecode_file_path) {
                is_successful = write_file(*arguments.bytecode_file_path, {reinterpret_cast<const char *>(bytecode.data()), bytecode.size()}) && is_successful;
            }

            if (arguments.executable_path) {
                std::error_code error;

                //on a disk that ignores case, this is only known when the bytecode file exists
                if (arguments.bytecode_file_path && std::filesystem::equivalent(get_command_path(*arguments.bytecode_file_path), get_command_path(*arguments.executable_path), error)) {
                    write_error(*arguments.executable_path, argument_parser::describe_same_file(argument_parser::out_option, argument_parser::compile_option));
                    is_successful = false;
                } else {
                    is_successful = write_executable(*arguments.executable_path, bytecode) && is_successful;
                }
            }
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

        return program_runner::run(arguments.path, [&](runtime &runtime) { return runtime.load(*program); }, p_errors);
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

            return parsed_arguments->has_output() ? command.write_output(*parsed_arguments) : command.run_file(*parsed_arguments);
        } catch (const std::exception &exception) {
            errors << exception.what() << '\n';

            return get_number(command_exit_code::internal_error);
        }
    }
} // shade
