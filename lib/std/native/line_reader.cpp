//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "line_reader.hpp"

namespace shade {
    std::optional<std::string> line_reader::read(std::istream &input) {
        std::string line;

        if (!std::getline(input, line)) {
            return std::nullopt;
        }

        //without a new line, the `\r` belongs to the text
        if (!input.eof() && line.ends_with('\r')) {
            line.pop_back();
        }

        return line;
    }
} // shade
