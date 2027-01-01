//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_OPEN_FILE_LIST_HPP
#define SHADE_OPEN_FILE_LIST_HPP

#include <cstdint>
#include <optional>
#include <unordered_map>

#include "open_file.hpp"

namespace shade {
    /// The open files of one runtime. Its destructor closes those that are left. See /docs/runtime/standard-library/files.md#in-c.
    class open_file_list {
        private:
            std::unordered_map<uint64_t, open_file> p_files;
            uint64_t p_last_number = 0;

        public:
            /// Returns the number of the file, which is never used again. It is never 0.
            [[nodiscard]] uint64_t add(open_file file);
            /// Throws if the file is closed.
            [[nodiscard]] open_file &get(uint64_t number);
            /// Takes the file out of the list. Gives nothing if it is closed.
            [[nodiscard]] std::optional<open_file> remove(uint64_t number);
    };
} // shade

#endif //SHADE_OPEN_FILE_LIST_HPP
