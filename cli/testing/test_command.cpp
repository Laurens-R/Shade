//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_command.hpp"

#include <chrono>
#include <format>
#include <optional>
#include <system_error>

#include <compiler/frontend/compiler.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/runtime/command_exit_code.hpp>
#include <shared/runtime/command_path.hpp>

#include "../file_compiler.hpp"
#include "test_finder.hpp"
#include "test_runner.hpp"

namespace shade {
    test_command::test_command(const command_arguments &arguments, std::ostream &output, std::ostream &errors) : p_arguments(arguments), p_report(output), p_errors(errors) {
    }

    void test_command::run_file(const std::string &path, const std::filesystem::path &project_folder) {
        if (!test_finder::has_test(get_command_path(path))) {
            return;
        }

        std::optional<bytecode_program> program;

        {
            //everything that is known about the source is released before the tests run
            compiler compiler;
            program = file_compiler::compile(compiler, path, {.is_debug_build = p_arguments.is_debug_build, .is_test_build = true, .project_folder = project_folder}, p_errors);
        }

        if (program) {
            test_runner::run(path, *program, p_arguments.test_filter.value_or(""), p_report, p_errors);
        } else {
            p_report.add_failed_file(path + " could not be compiled");
        }
    }

    void test_command::run_files() {
        const auto path = get_command_path(p_arguments.path);
        std::error_code error;

        if (!std::filesystem::is_directory(path, error)) {
            run_file(p_arguments.path, {});
            return;
        }

        for (const auto &file : test_finder::find_files(path)) {
            run_file(get_command_text(file), path);
        }
    }

    std::string test_command::describe_no_tests() const {
        return p_arguments.test_filter ? std::format("No test has `{}` in its path.", *p_arguments.test_filter) : std::format("There are no tests in `{}`.", p_arguments.path);
    }

    int32_t test_command::run(const command_arguments &arguments, std::ostream &output, std::ostream &errors) {
        const auto start = std::chrono::steady_clock::now();
        test_command command(arguments, output, errors);
        command.run_files();

        if (command.p_report.is_empty()) {
            output << command.describe_no_tests() << '\n';

            return get_number(command_exit_code::program_error);
        }

        command.p_report.finish(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start));

        return command.p_report.has_failures() ? get_number(command_exit_code::program_error) : 0;
    }
} // shade
