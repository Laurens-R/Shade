//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_LINE_READER_HPP
#define SHADE_LINE_READER_HPP

#include <istream>
#include <optional>
#include <string>

namespace shade {
    /// Reads a line of text, for the console and for files. See /docs/runtime/standard-library/console.md#reading.
    class line_reader {
        public:
            /// The next line without its new line, or nothing if nothing is left.
            [[nodiscard]] static std::optional<std::string> read(std::istream &input);
    };
} // shade

#endif //SHADE_LINE_READER_HPP
