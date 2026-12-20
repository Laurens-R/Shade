#pragma once

#include <array>
#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace shade {
    /// A map with an enum or integer as its key, stored as an array with a place for every possible key.
    template <typename TKey, typename TValue, std::size_t Capacity = 256>
    class dense_enum_map {
        static_assert(std::is_enum_v<TKey> || std::is_integral_v<TKey>, "dense_enum_map requires an enum or integral key type.");

        private:
            std::array<TValue, Capacity> p_table;

        public:
            using key_type = TKey;
            using value_type = TValue;

            /// Every key without an item gets the default value. Throws `std::out_of_range` if a key does not fit in the table.
            template <std::size_t ItemCount>
            constexpr dense_enum_map(const std::pair<TKey, TValue> (&items)[ItemCount], TValue default_value = TValue{}) : p_table{} {
                p_table.fill(default_value);

                for (const auto &[key, value] : items) {
                    const auto index = static_cast<std::size_t>(key);

                    if (index >= Capacity) {
                        throw std::out_of_range("dense_enum_map: key exceeds capacity");
                    }

                    p_table[index] = value;
                }
            }

            [[nodiscard]] constexpr const TValue &operator[](TKey key) const noexcept {
                return p_table[static_cast<std::size_t>(key)];
            }

            [[nodiscard]] constexpr const TValue &operator[](std::size_t index) const noexcept {
                return p_table[index];
            }

            [[nodiscard]] constexpr std::size_t size() const noexcept {
                return Capacity;
            }

            [[nodiscard]] constexpr auto begin() const noexcept {
                return p_table.begin();
            }

            [[nodiscard]] constexpr auto end() const noexcept {
                return p_table.end();
            }
    };

    /// Creates the map at compile time, so a key that does not fit is a compile error.
    template <typename TKey, typename TValue, std::size_t Capacity = 256, std::size_t ItemCount>
    consteval dense_enum_map<TKey, TValue, Capacity> make_map(const std::pair<TKey, TValue> (&items)[ItemCount], TValue default_value = TValue{}) {
        return dense_enum_map<TKey, TValue, Capacity>(items, default_value);
    }
} // shade
