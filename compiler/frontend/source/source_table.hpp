//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_SOURCE_TABLE_HPP
#define SHADE_SOURCE_TABLE_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/cstring.hpp>

#include "../meta/source_position.hpp"

namespace shade {
    /// The files of a program, and the parts into which imports divide them. See /docs/compiler/source-loading.md#files-and-parts.
    class source_table {
        private:
            /// A continuous piece of one file.
            struct file_part {
                file_number file{0};
                /// The place in the file where the part starts.
                uint32_t line = 1;
                uint32_t column = 1;
            };

            /// The names of the files. The main file is always the first one, and has no name until it is known.
            std::vector<cstring> p_files{cstring::empty()};
            /// The real path of each file, which is empty for a text that is not a file.
            std::vector<std::filesystem::path> p_paths{std::filesystem::path()};
            /// The first part is always the start of the main file.
            std::vector<file_part> p_parts{file_part()};

        public:
            void set_main_file(const cstring &name, const std::filesystem::path &real_path = {});

            file_number add_file(const cstring &name, const std::filesystem::path &real_path = {});

            /// Starts a new part after all others, and returns its number. If it is not the first part of its file, the place is that of the import before it.
            uint32_t add_part(file_number file, uint32_t line = 1, uint32_t column = 1);

            [[nodiscard]] const std::vector<cstring> &get_files() const;

            [[nodiscard]] file_number get_file(const source_position &position) const;

            [[nodiscard]] const cstring &get_file_name(const source_position &position) const;

            /// The real path of the file, to find the file itself. Never used in a message. Empty for a text that is not a file.
            [[nodiscard]] const std::filesystem::path &get_path(const source_position &position) const;

            /// The position of a place in a file, which can be compared with other positions. Empty if the program does not have the file.
            [[nodiscard]] std::optional<source_position> find_position(const std::filesystem::path &real_path, uint32_t line, uint32_t column) const;

            /// The position of something in the bytecode, without a column. It has the first part of its file, so it cannot be compared with other positions.
            [[nodiscard]] source_position get_position(const bytecode_position &position) const;
    };
} // shade

#endif //SHADE_SOURCE_TABLE_HPP
