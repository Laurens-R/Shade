//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "needed_parts.hpp"

#include <algorithm>

namespace shade {
    needed_parts::needed_parts(const bytecode_program &program) : p_functions(program.functions.size(), false), p_kept_functions(program.functions.size(), false), p_structs(program.structs.size(), false), p_function_types(program.function_types.size(), false) {
    }

    void needed_parts::add(std::vector<bool> &parts, const needed_part part) {
        if (!parts[part.index]) {
            parts[part.index] = true;
            p_new_parts.push_back(part);
        }
    }

    void needed_parts::add_used_function(const function_number function) {
        add(p_functions, {.kind = needed_part_kind::function, .index = get_index(function)});
    }

    void needed_parts::add_kept_function(const std::optional<function_number> &function) {
        if (function) {
            p_kept_functions[get_index(*function)] = true;
            add_used_function(*function);
        }
    }

    void needed_parts::add_struct(const size_t index) {
        add(p_structs, {.kind = needed_part_kind::exchanged_struct, .index = index});
    }

    void needed_parts::add_function_type(const size_t index) {
        add(p_function_types, {.kind = needed_part_kind::exchanged_function_type, .index = index});
    }

    bool needed_parts::has_function(const function_number function) const {
        return p_functions[get_index(function)];
    }

    bool needed_parts::has_kept_function(const function_number function) const {
        return p_kept_functions[get_index(function)];
    }

    bool needed_parts::has_struct(const size_t index) const {
        return p_structs[index];
    }

    bool needed_parts::has_all_functions() const {
        return !std::ranges::contains(p_functions, false);
    }

    std::optional<needed_part> needed_parts::take_new_part() {
        if (p_new_parts.empty()) {
            return std::nullopt;
        }

        const auto part = p_new_parts.back();
        p_new_parts.pop_back();

        return part;
    }
} // shade
