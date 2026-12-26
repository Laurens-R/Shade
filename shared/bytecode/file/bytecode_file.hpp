//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_FILE_HPP
#define SHADE_BYTECODE_FILE_HPP

#include <cstddef>
#include <expected>
#include <span>
#include <vector>

#include "../bytecode_program.hpp"
#include "bytecode_file_error.hpp"

namespace shade {
    /// Stores a program as the bytes of a file, and gets it back. See /docs/compiler/code-generation/bytecode-file.md.
    class bytecode_file {
        public:
            static std::vector<std::byte> write(const bytecode_program &program);

            /// The program is complete and every enum in it exists, but nothing else has been checked. The verifier does that when the program is loaded.
            static std::expected<bytecode_program, bytecode_file_error> read(std::span<const std::byte> bytes);
    };
} // shade

#endif //SHADE_BYTECODE_FILE_HPP
