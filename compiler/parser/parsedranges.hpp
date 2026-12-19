//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_PARSEDRANGES_HPP
#define SHADE_PARSEDRANGES_HPP

#include <unordered_map>
#include <vector>
#include <optional>

#include "shared/utils/cstring.hpp"

namespace shade {
    struct parsed_range {
        cstring key;
        size_t from_token_index = 0;
        size_t to_token_index = 0;
    };

    struct parsed_ranges {
        private:
            std::vector<parsed_range> _captured_ranges;
            std::unordered_map<std::string_view, size_t> _captured_ranges_by_key;

        public:
            std::vector<parsed_ranges> child_results;

            cstring failure_message;
            cstring type_key;
            size_t range_from_index = 0;
            size_t range_to_index = 0;
            bool matched = true;

            void reset();

            void add_captured_range(size_t from, size_t to, const cstring &key);

            std::optional<parsed_range> get_captured_range(const cstring &key) const;

            bool contains_key(const cstring &key) const;

            size_t get_size() const;

            std::optional<parsed_range> get_captured_range_at(const size_t index) const;
    };
} // shade

#endif //SHADE_PARSEDRANGES_HPP
