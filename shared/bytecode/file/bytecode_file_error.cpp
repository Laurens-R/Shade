//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "bytecode_file_error.hpp"

#include <format>

namespace shade {
    bytecode_file_error bytecode_file_error::create_unreadable() {
        return {.kind = bytecode_file_error_kind::unreadable, .text = "The file cannot be read."};
    }

    bytecode_file_error bytecode_file_error::create_no_bytecode() {
        return {.kind = bytecode_file_error_kind::no_bytecode, .text = "The file does not contain Shade bytecode."};
    }

    bytecode_file_error bytecode_file_error::create_other_version(const toolset_version &version) {
        return {.kind = bytecode_file_error_kind::other_version, .text = std::format("The bytecode was made by version {} of Shade, and this is version {}.", version.get_text(), current_toolset_version.get_text())};
    }

    bytecode_file_error bytecode_file_error::create_other_build() {
        return {.kind = bytecode_file_error_kind::other_build, .text = "The bytecode was made by another build of Shade."};
    }

    bytecode_file_error bytecode_file_error::create_damaged() {
        return {.kind = bytecode_file_error_kind::damaged, .text = "The bytecode is damaged."};
    }
} // shade
