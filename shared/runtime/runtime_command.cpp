//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "runtime_command.hpp"

#include <exception>
#include <string>

#include <runtime/runtime.hpp>
#include <runtime/standard_output.hpp>
#include <shared/bytecode/file/bytecode_file_error.hpp>

#include "command_exit_code.hpp"
#include "command_path.hpp"
#include "embedded_program.hpp"
#include "program_runner.hpp"

namespace shade {
    int32_t runtime_command::run(const std::filesystem::path &executable, const std::span<const std::string_view> arguments, std::ostream &errors) {
        standard_output::write_bytes_unchanged();

        try {
            const auto bytecode = embedded_program::find(executable);

            if (!bytecode) {
                //it can be a standalone executable, so it must not run something else
                const auto error = bytecode.error() == embedded_program_find_error::bytecode_is_damaged ? bytecode_file_error::create_damaged() : bytecode_file_error::create_unreadable();
                errors << get_command_text(executable) << ": error: " << error.text << '\n';

                return get_number(command_exit_code::program_error);
            }

            if (*bytecode) {
                return program_runner::run(get_command_text(executable), [&](runtime &runtime) { return runtime.load_bytes(**bytecode); }, errors);
            }

            if (arguments.empty() || arguments.front().empty()) {
                errors << usage << '\n';

                return get_number(command_exit_code::wrong_use);
            }

            const std::string path(arguments.front());

            return program_runner::run(path, [&](runtime &runtime) { return runtime.load_file(get_command_path(path)); }, errors);
        } catch (const std::exception &exception) {
            errors << exception.what() << '\n';

            return get_number(command_exit_code::internal_error);
        }
    }
} // shade
