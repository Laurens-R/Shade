//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "source_table.hpp"

#include <algorithm>
#include <cstddef>
#include <tuple>

#include "../compiler_exception.hpp"

namespace shade {
    void source_table::set_main_file(const cstring &name, const std::filesystem::path &real_path) {
        p_files.front() = name;
        p_paths.front() = real_path;
    }

    file_number source_table::add_file(const cstring &name, const std::filesystem::path &real_path) {
        p_files.push_back(name);
        p_paths.push_back(real_path);

        return create_number<file_number>(p_files.size() - 1);
    }

    uint32_t source_table::add_part(const file_number file, const uint32_t line, const uint32_t column) {
        p_parts.push_back({.file = file, .line = line, .column = column});

        return static_cast<uint32_t>(p_parts.size() - 1);
    }

    const std::vector<cstring> &source_table::get_files() const {
        return p_files;
    }

    file_number source_table::get_file(const source_position &position) const {
        return p_parts[position.part].file;
    }

    const cstring &source_table::get_file_name(const source_position &position) const {
        return p_files[get_index(get_file(position))];
    }

    const std::filesystem::path &source_table::get_path(const source_position &position) const {
        return p_paths[get_index(get_file(position))];
    }

    std::optional<source_position> source_table::find_position(const std::filesystem::path &real_path, const uint32_t line, const uint32_t column) const {
        const auto path = std::ranges::find(p_paths, real_path);

        if (path == p_paths.end()) {
            return std::nullopt;
        }

        const auto file = create_number<file_number>(static_cast<size_t>(path - p_paths.begin()));

        //the parts of a file are in the order of that file
        for (size_t part = p_parts.size(); part-- > 0;) {
            const auto &candidate = p_parts[part];

            if (candidate.file == file && std::tie(candidate.line, candidate.column) <= std::tie(line, column)) {
                return source_position{.part = static_cast<uint32_t>(part), .line = line, .column = column};
            }
        }

        return std::nullopt;
    }

    source_position source_table::get_position(const bytecode_position &position) const {
        const auto part = std::ranges::find(p_parts, position.file, &file_part::file);

        if (part == p_parts.end()) {
            throw compiler_exception("source_table: this file has no part, so nothing in the bytecode can come from it.");
        }

        return {.part = static_cast<uint32_t>(part - p_parts.begin()), .line = position.line};
    }
} // shade
