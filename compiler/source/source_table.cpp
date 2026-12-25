//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "source_table.hpp"

namespace shade {
    void source_table::set_main_file(const cstring &name) {
        p_files.front() = name;
    }

    file_number source_table::add_file(const cstring &name) {
        p_files.push_back(name);

        return create_number<file_number>(p_files.size() - 1);
    }

    uint32_t source_table::add_part(const file_number file) {
        p_parts.push_back(file);

        return static_cast<uint32_t>(p_parts.size() - 1);
    }

    const std::vector<cstring> &source_table::get_files() const {
        return p_files;
    }

    file_number source_table::get_file(const source_position &position) const {
        return p_parts[position.part];
    }

    const cstring &source_table::get_file_name(const source_position &position) const {
        return p_files[get_index(get_file(position))];
    }
} // shade
