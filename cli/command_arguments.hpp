//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_COMMAND_ARGUMENTS_HPP
#define SHADE_COMMAND_ARGUMENTS_HPP

#include <optional>
#include <string>

namespace shade {
    /// What the user has asked the command to do. See /docs/runtime/loading-and-running.md#options.
    struct command_arguments {
        /// The file to run.
        std::string path;
        bool is_debug_build = false;
        /// Where the AST is written as text. Empty if that is not asked for.
        std::optional<std::string> ast_path;
        /// The same for the bytecode.
        std::optional<std::string> bytecode_path;

        /// Whether something is written instead of running the program.
        [[nodiscard]] bool has_dump() const {
            return ast_path || bytecode_path;
        }
    };
} // shade

#endif //SHADE_COMMAND_ARGUMENTS_HPP
