//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_SOURCE_TABLE_HPP
#define SHADE_SOURCE_TABLE_HPP

#include <cstdint>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/cstring.hpp>

#include "../meta/source_position.hpp"

namespace shade {
    /// The files of a program, and the parts into which imports divide them. See /docs/compiler/source-loading.md#files-and-parts.
    class source_table {
        private:
            /// The names of the files. The main file is always the first one, and has no name until it is known.
            std::vector<cstring> p_files{cstring::empty()};
            /// For each part, the file that it belongs to. The first part is always the start of the main file.
            std::vector<file_number> p_parts{file_number{0}};

        public:
            void set_main_file(const cstring &name);

            file_number add_file(const cstring &name);

            /// Starts a new part after all others, and returns its number.
            uint32_t add_part(file_number file);

            [[nodiscard]] const std::vector<cstring> &get_files() const;

            [[nodiscard]] file_number get_file(const source_position &position) const;

            [[nodiscard]] const cstring &get_file_name(const source_position &position) const;

            /// The position of something in the bytecode, without a column. It has the first part of its file, so it cannot be compared with other positions.
            [[nodiscard]] source_position get_position(const bytecode_position &position) const;
    };
} // shade

#endif //SHADE_SOURCE_TABLE_HPP
