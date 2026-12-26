//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_RUNTIME_COMMAND_HPP
#define SHADE_RUNTIME_COMMAND_HPP

#include <cstdint>
#include <filesystem>
#include <ostream>
#include <span>
#include <string_view>

namespace shade {
    /// The program `shade-run`, and every standalone executable that is made from it. See /docs/runtime/standalone-programs.md#the-runtime-executable.
    class runtime_command {
        public:
            /// How `shade-run` must be used.
            static constexpr std::string_view usage = "Usage: shade-run <file.sbc>";

            /// Returns the exit code. The executable is the program that runs now: if there is bytecode in it, that is what runs. Otherwise, the first argument is the file to run. The arguments do not contain the name of the program. All errors are written to the stream.
            static int32_t run(const std::filesystem::path &executable, std::span<const std::string_view> arguments, std::ostream &errors);
    };
} // shade

#endif //SHADE_RUNTIME_COMMAND_HPP
