//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#include "parsedranges.hpp"

namespace shade {
    void parsed_ranges::reset() {
        _captured_ranges.clear();
        _captured_ranges_by_key.clear();
    }

    void parsed_ranges::add_captured_range(size_t from, size_t to, const cstring &key) {
        _captured_ranges.emplace_back(key, from, to);
        _captured_ranges_by_key.insert_or_assign(key.to_c_string(), _captured_ranges.size() - 1);
    }

    std::optional<parsed_range> parsed_ranges::get_captured_range(const cstring &key) const {
        if (!_captured_ranges_by_key.contains(key.to_c_string())) {
            return std::nullopt;
        }
        return _captured_ranges[_captured_ranges_by_key.at(key.to_c_string())];
    }

    bool parsed_ranges::contains_key(const cstring &key) const  {
        return _captured_ranges_by_key.contains(key.to_c_string());
    }

    size_t parsed_ranges::get_size() const {
        return _captured_ranges.size();
    }

    std::optional<parsed_range> parsed_ranges::get_captured_range_at(const size_t index) const {
        if (index >= _captured_ranges.size()) {
            return std::nullopt;
        }
        return _captured_ranges[index];
    }

} // shade