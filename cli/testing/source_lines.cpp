//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "source_lines.hpp"

#include <fstream>
#include <utility>

#include <shared/runtime/command_path.hpp>

namespace shade {
    const std::vector<std::string> &source_lines::get_lines(const std::string &file) {
        const auto [entry, is_new] = p_files.try_emplace(file);

        if (is_new) {
            std::ifstream stream(get_command_path(file), std::ios::binary);

            for (std::string line; std::getline(stream, line);) {
                entry->second.push_back(std::move(line));
            }
        }

        return entry->second;
    }

    std::string_view source_lines::find(const source_place &place) {
        const auto &lines = get_lines(place.file);

        if (place.line == 0 || place.line > lines.size()) {
            return {};
        }

        constexpr std::string_view spaces = " \t\r";
        const std::string_view line = lines[place.line - 1];
        const auto start = line.find_first_not_of(spaces);

        return start == std::string_view::npos ? std::string_view() : line.substr(start, line.find_last_not_of(spaces) - start + 1);
    }
} // shade
