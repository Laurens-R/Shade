//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMMAND_HPP
#define SHADE_COMMAND_HPP

#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

#include <shared/bytecode/bytecode_program.hpp>

#include "command_exit_code.hpp"

namespace shade {
    /// The `shade` command: compiles, loads and runs one file. See /docs/runtime/loading-and-running.md#the-command.
    class command {
        private:
            struct command_arguments {
                std::string path;
                bool is_debug_build = false;
            };

            std::ostream &p_errors;

            explicit command(std::ostream &errors);

            /// Empty if the command is used in a wrong way.
            static std::optional<command_arguments> read_arguments(std::span<const std::string_view> arguments);

            /// Writes the errors and warnings. The compiler and everything that it knows about the source are released before the program runs.
            [[nodiscard]] std::optional<bytecode_program> compile_file(const command_arguments &arguments) const;

            [[nodiscard]] int32_t run_file(const command_arguments &arguments) const;

        public:
            /// Returns the exit code. The arguments do not contain the name of the command. All errors and warnings are written to the stream.
            static int32_t run(std::span<const std::string_view> arguments, std::ostream &errors);
    };
} // shade

#endif //SHADE_COMMAND_HPP
