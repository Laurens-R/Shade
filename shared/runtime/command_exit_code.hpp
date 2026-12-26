//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMMAND_EXIT_CODE_HPP
#define SHADE_COMMAND_EXIT_CODE_HPP

#include <cstdint>

namespace shade {
    /// The exit codes of `shade` and `shade-run` themselves. Otherwise, they give the exit code of the program. See /docs/runtime/loading-and-running.md#the-command.
    enum class command_exit_code : int32_t {
        /// A compile error, load error or runtime error.
        program_error = 1,
        wrong_use = 2,
        /// The program needs something that is not supported yet, or there is a mistake in Shade.
        internal_error = 3
    };

    constexpr int32_t get_number(const command_exit_code code) {
        return static_cast<int32_t>(code);
    }
} // shade

#endif //SHADE_COMMAND_EXIT_CODE_HPP
