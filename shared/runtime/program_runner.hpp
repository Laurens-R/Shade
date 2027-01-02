//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_PROGRAM_RUNNER_HPP
#define SHADE_PROGRAM_RUNNER_HPP

#include <cstdint>
#include <expected>
#include <functional>
#include <ostream>
#include <string>
#include <vector>

#include <runtime/load_error.hpp>
#include <runtime/memory/memory_origin.hpp>

namespace shade {
    class runtime;

    /// Loads and runs a program for `shade` and `shade-run`. See /docs/runtime/standalone-programs.md#classes.
    class program_runner {
        public:
            /// Uses one of the methods of the runtime to load the program.
            using load_function = std::function<std::expected<void, std::vector<load_error>>(runtime &)>;

            /// The text of a load error, which starts with the path of the program.
            static std::string describe(const std::string &path, const load_error &error);

            /// The text about blocks that were left, such as `1 block was not released.`
            static std::string describe_blocks(const memory_origin &origin);

            /// Returns the exit code. The path is that of the file with the program: C libraries are also looked for in its folder, and the load errors start with it. All errors are written to the stream.
            static int32_t run(const std::string &path, const load_function &load, std::ostream &errors);
    };
} // shade

#endif //SHADE_PROGRAM_RUNNER_HPP
