//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_TEXT_HASH_HPP
#define SHADE_TEXT_HASH_HPP

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace shade {
    /// Lets a table with texts as keys be searched with a view, so that the text does not have to be copied for it.
    struct text_hash {
        using is_transparent = void;

        [[nodiscard]] size_t operator()(const std::string_view text) const {
            return std::hash<std::string_view>()(text);
        }
    };

    template <typename value>
    using text_map = std::unordered_map<std::string, value, text_hash, std::equal_to<>>;
} // shade

#endif //SHADE_TEXT_HASH_HPP
