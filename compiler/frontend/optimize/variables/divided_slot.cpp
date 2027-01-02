//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "divided_slot.hpp"

#include <algorithm>
#include <iterator>

#include "slot_uses.hpp"

namespace shade {
    namespace {
        bool is_element(const uint64_t offset, const bytecode_type type, const uint64_t element_offset, const bytecode_type element_type) {
            return slot_part{.offset = offset, .type = type}.find_element(element_offset, element_type).has_value();
        }

        /// Never a SIMD type, because a program with those needs another processor.
        bytecode_type get_largest_integer(const uint64_t size) {
            if (size >= 8) {
                return bytecode_type::i64;
            }

            if (size >= 4) {
                return bytecode_type::i32;
            }

            return size >= 2 ? bytecode_type::i16 : bytecode_type::i8;
        }
    }

    divided_slot::addition divided_slot::add(const uint64_t offset, const bytecode_type type) {
        const uint64_t end = offset + get_size(type);
        const auto first = p_parts.lower_bound(offset);

        if (first != p_parts.end() && first->first == offset && first->second == type) {
            return addition::known;
        }

        //the part that starts at the same place or before it
        if (const auto next = p_parts.upper_bound(offset); next != p_parts.begin() && is_element(std::prev(next)->first, std::prev(next)->second, offset, type)) {
            return addition::known;
        }

        const auto last = p_parts.lower_bound(end);
        const bool has_only_elements = std::all_of(first, last, [offset, type](const auto &part) {
            return is_element(offset, type, part.first, part.second);
        });

        if (is_inside_part(offset) || !has_only_elements) {
            return addition::impossible;
        }

        p_parts.erase(first, last);
        p_parts.emplace(offset, type);

        return addition::added;
    }

    bool divided_slot::is_inside_part(const uint64_t offset) const {
        const auto next = p_parts.lower_bound(offset);

        return next != p_parts.begin() && std::prev(next)->first + get_size(std::prev(next)->second) > offset;
    }

    std::optional<copied_part> divided_slot::find_missing_part(const uint64_t start, const uint64_t end) const {
        uint64_t offset = start;
        auto next = p_parts.lower_bound(start);

        while (next != p_parts.end() && next->first == offset) {
            offset += get_size(next->second);
            ++next;
        }

        if (offset >= end) {
            return std::nullopt;
        }

        const uint64_t missing_end = next == p_parts.end() ? end : std::min(end, next->first);

        return copied_part{.distance = offset, .type = get_largest_integer(missing_end - offset)};
    }

    std::vector<copied_part> divided_slot::get_parts(const uint64_t start, const uint64_t end) const {
        std::vector<copied_part> parts;

        for (auto part = p_parts.lower_bound(start); part != p_parts.end() && part->first < end; ++part) {
            parts.push_back({.distance = part->first - start, .type = part->second});
        }

        return parts;
    }
} // shade
