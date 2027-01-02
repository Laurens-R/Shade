//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMMAND_HPP
#define SHADE_COMMAND_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

#include <shared/bytecode/bytecode_program.hpp>

#include "command_arguments.hpp"

namespace shade {
    class compiler;

    /// The `shade` command: compiles, loads and runs one file, stores it to run it later, or runs tests. See /docs/runtime/loading-and-running.md#the-command.
    class command {
        private:
            std::ostream &p_errors;

            explicit command(std::ostream &errors);

            void write_error(const std::string &path, std::string_view text) const;

            /// Writes a dump or the bytecode to a file, or the error if that is not possible. Returns whether it is written.
            [[nodiscard]] bool write_file(const std::string &path, std::string_view contents) const;

            /// The same for a standalone executable.
            [[nodiscard]] bool write_executable(const std::string &path, std::span<const std::byte> bytecode) const;

            /// Writes the errors and warnings. The compiler keeps everything that is known about the source.
            [[nodiscard]] std::optional<bytecode_program> compile_file(const command_arguments &arguments, compiler &compiler) const;

            /// Only compiles the file, and writes what is asked for.
            [[nodiscard]] int32_t write_output(const command_arguments &arguments) const;

            [[nodiscard]] int32_t run_file(const command_arguments &arguments) const;

        public:
            /// Returns the exit code. The arguments do not contain the name of the command. The results of tests are written to the output, which must be the standard output to have them in the right order with what the tests write. All errors and warnings are written to the other stream.
            static int32_t run(std::span<const std::string_view> arguments, std::ostream &output, std::ostream &errors);
    };
} // shade

#endif //SHADE_COMMAND_HPP
