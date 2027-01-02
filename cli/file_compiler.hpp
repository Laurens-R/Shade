//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_FILE_COMPILER_HPP
#define SHADE_FILE_COMPILER_HPP

#include <optional>
#include <ostream>
#include <string>

#include <compiler/frontend/compile_options.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    class compiler;

    /// Compiles a file for the command. See /docs/runtime/loading-and-running.md#the-command.
    class file_compiler {
        private:
            static void write_diagnostics(const compiler &compiler, std::ostream &errors);

        public:
            /// Adds the lib folder of the command to the options, and writes the errors and warnings to the stream. The compiler keeps everything that is known about the source.
            [[nodiscard]] static std::optional<bytecode_program> compile(compiler &compiler, const std::string &path, compile_options options, std::ostream &errors);
    };
} // shade

#endif //SHADE_FILE_COMPILER_HPP
