//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DUMP_WRITER_HPP
#define SHADE_DUMP_WRITER_HPP

#include <string_view>

namespace shade {
    /// Writes a dump of the command to a file. See /docs/runtime/loading-and-running.md#writing-a-dump.
    class dump_writer {
        public:
            /// Replaces the file if it exists. Returns whether everything has been written.
            [[nodiscard]] static bool write(std::string_view path, std::string_view text);
    };
} // shade

#endif //SHADE_DUMP_WRITER_HPP
