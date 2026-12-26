//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_GROUPED_VALUES_HPP
#define SHADE_GROUPED_VALUES_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace shade {
    /// Several lists of numbers that are filled at the same time. They are together in one list, because a list of lists needs memory for each of them.
    class grouped_values {
        private:
            struct added_value {
                uint32_t group = 0;
                uint32_t value = 0;
            };

            std::vector<added_value> p_added_values;
            std::vector<uint32_t> p_values;
            /// For each group the index of its first value. The next one has the end of its values.
            std::vector<uint32_t> p_first_values;

        public:
            explicit grouped_values(const size_t group_count) : p_first_values(group_count + 1, 0) {
            }

            void add(const size_t group, const size_t value) {
                p_added_values.push_back({.group = static_cast<uint32_t>(group), .value = static_cast<uint32_t>(value)});
            }

            /// Must be called once, after the last `add` and before the first `get`.
            void finish() {
                for (const auto &added : p_added_values) {
                    ++p_first_values[added.group];
                }

                uint32_t end = 0;

                for (auto &first_value : p_first_values) {
                    end += first_value;
                    first_value = end;
                }

                p_values.resize(p_added_values.size());

                //from the last value to the first one, each group is filled from its end to its start
                for (size_t index = p_added_values.size(); index > 0; --index) {
                    const auto &added = p_added_values[index - 1];
                    p_values[--p_first_values[added.group]] = added.value;
                }
            }

            [[nodiscard]] size_t get_group_count() const {
                return p_first_values.size() - 1;
            }

            /// The values of the group, in the order in which they were added.
            [[nodiscard]] std::span<const uint32_t> get(const size_t group) const {
                return std::span(p_values).subspan(p_first_values[group], p_first_values[group + 1] - p_first_values[group]);
            }
    };
} // shade

#endif //SHADE_GROUPED_VALUES_HPP
