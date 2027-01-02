//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SOURCE_LINES_HPP
#define SHADE_SOURCE_LINES_HPP

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <runtime/source_place.hpp>

namespace shade {
    /// The lines of the source that failures are in. Each file is read once.
    class source_lines {
        private:
            /// By the name of the file. A file that cannot be read has no lines.
            std::unordered_map<std::string, std::vector<std::string>> p_files;

            [[nodiscard]] const std::vector<std::string> &get_lines(const std::string &file);

        public:
            /// The line without the spaces around it. Empty if the file cannot be read, or does not have the line.
            [[nodiscard]] std::string_view find(const source_place &place);
    };
} // shade

#endif //SHADE_SOURCE_LINES_HPP
