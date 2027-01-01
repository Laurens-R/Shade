//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "open_file_list.hpp"

#include <stdexcept>
#include <utility>

namespace shade {
    uint64_t open_file_list::add(open_file file) {
        p_files.emplace(++p_last_number, std::move(file));

        return p_last_number;
    }

    open_file &open_file_list::get(const uint64_t number) {
        const auto position = p_files.find(number);

        if (position == p_files.end()) {
            throw std::logic_error("The file is closed.");
        }

        return position->second;
    }

    std::optional<open_file> open_file_list::remove(const uint64_t number) {
        auto node = p_files.extract(number);

        if (node.empty()) {
            return std::nullopt;
        }

        return std::move(node.mapped());
    }
} // shade
