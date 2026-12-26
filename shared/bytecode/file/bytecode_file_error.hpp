//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_FILE_ERROR_HPP
#define SHADE_BYTECODE_FILE_ERROR_HPP

#include <cstdint>
#include <string>

#include <shared/toolset_version.hpp>

namespace shade {
    enum class bytecode_file_error_kind : uint8_t {
        /// Only for the one who opens the file, because `bytecode_file` gets its bytes.
        unreadable,
        no_bytecode,
        other_version,
        other_build,
        damaged
    };

    /// Why a file with bytecode cannot be used. See /docs/compiler/code-generation/bytecode-file.md#reading.
    struct bytecode_file_error {
        bytecode_file_error_kind kind = bytecode_file_error_kind::damaged;
        std::string text;

        static bytecode_file_error create_unreadable();
        static bytecode_file_error create_no_bytecode();
        /// The version is the one in the file.
        static bytecode_file_error create_other_version(const toolset_version &version);
        static bytecode_file_error create_other_build();
        static bytecode_file_error create_damaged();

        bool operator==(const bytecode_file_error &) const = default;
    };
} // shade

#endif //SHADE_BYTECODE_FILE_ERROR_HPP
