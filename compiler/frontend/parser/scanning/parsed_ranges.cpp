//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#include "parsed_ranges.hpp"

#include <cstddef>
#include <optional>
#include <ranges>
#include <string_view>

namespace shade {
    void parsed_ranges::reset() {
        p_captured_ranges.clear();
    }

    void parsed_ranges::add_captured_range(const size_t from, const size_t to, const std::string_view key) {
        if (p_captured_ranges.empty()) {
            //enough for most rules, so that the list does not have to grow a few times for each construct
            constexpr size_t usual_range_count = 4;
            p_captured_ranges.reserve(usual_range_count);
        }

        p_captured_ranges.emplace_back(key, from, to);
    }

    std::optional<parsed_range> parsed_ranges::get_captured_range(const std::string_view key) const {
        //a rule captures only a few ranges. The last one counts if a key is used more than once.
        for (const auto &range : p_captured_ranges | std::views::reverse) {
            if (range.key == key) {
                return range;
            }
        }
        return std::nullopt;
    }

    bool parsed_ranges::contains_key(const std::string_view key) const {
        return get_captured_range(key).has_value();
    }

    size_t parsed_ranges::get_size() const {
        return p_captured_ranges.size();
    }

    std::optional<parsed_range> parsed_ranges::get_captured_range_at(const size_t index) const {
        if (index >= p_captured_ranges.size()) {
            return std::nullopt;
        }
        return p_captured_ranges[index];
    }
} // shade
