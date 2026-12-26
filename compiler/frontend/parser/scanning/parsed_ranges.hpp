//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_PARSEDRANGES_HPP
#define SHADE_PARSEDRANGES_HPP

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace shade {
    struct parsed_range {
        /// Only refers to the text, so this must be a text that always exists, such as one of the `range_keys`.
        std::string_view key;
        size_t from_token_index = 0;
        size_t to_token_index = 0;
    };

    struct parsed_ranges {
        private:
            std::vector<parsed_range> p_captured_ranges;

        public:
            std::vector<parsed_ranges> child_results;

            std::string_view failure_message;
            std::string_view type_key;
            size_t range_from_index = 0;
            size_t range_to_index = 0;
            bool matched = true;

            void reset();

            void add_captured_range(size_t from, size_t to, std::string_view key);

            std::optional<parsed_range> get_captured_range(std::string_view key) const;

            bool contains_key(std::string_view key) const;

            size_t get_size() const;

            std::optional<parsed_range> get_captured_range_at(const size_t index) const;
    };
} // shade

#endif //SHADE_PARSEDRANGES_HPP
