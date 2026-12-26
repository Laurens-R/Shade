//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_STORED_PROGRAM_HPP
#define SHADE_STORED_PROGRAM_HPP

#include <expected>
#include <string>
#include <utility>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>

/// Writes a program as a file and reads it again, so that a test runs what the file contains. Gives an error if anything is different after it.
inline std::expected<shade::bytecode_program, std::string> store_and_read(const shade::bytecode_program &program) {
    const auto file = shade::bytecode_file::write(program);
    auto result = shade::bytecode_file::read(file);

    if (!result) {
        return std::unexpected("file error: " + result.error().text);
    }

    if (*result != program || shade::bytecode_file::write(*result) != file) {
        return std::unexpected("file error: the program is not the same after writing and reading it");
    }

    return std::move(*result);
}

#endif //SHADE_STORED_PROGRAM_HPP
