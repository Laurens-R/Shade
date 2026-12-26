//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_NAME_TABLE_HPP
#define SHADE_NAME_TABLE_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include "../../../shared/limits.hpp"
#include "../../../shared/utils/cstring.hpp"
#include "../../../shared/utils/text_hash.hpp"

namespace shade {
    /// Finds the definitions with a name in a list, without going through a long list. The results are always those of going through the list.
    /// The owner of the list keeps this table next to it, and gives the list to every method. See /docs/compiler/parser/definitions.md#finding-a-name.
    class name_table {
        private:
            /// The positions in the list, and no pointers, so that a copy of the owner can use a copy of the table.
            text_map<std::vector<size_t>> p_positions;
            /// The number of definitions at the start of the list that the table knows.
            size_t p_known_count = 0;

            void add_names_before(const auto &definitions, const size_t end_index) {
                for (; p_known_count < end_index; ++p_known_count) {
                    p_positions[definitions[p_known_count].name.to_std_string()].push_back(p_known_count);
                }
            }

            /// Gives every definition with this name to the visitor, in the order of the list, until it returns true.
            void visit(auto &definitions, const cstring &name, const auto &visitor) {
                if (definitions.size() <= limits::names_without_table) {
                    for (auto &definition : definitions) {
                        if (definition.name == name && visitor(definition)) {
                            return;
                        }
                    }

                    return;
                }

                add_names_before(definitions, definitions.size());

                const auto positions = p_positions.find(name.to_std_string_view());

                if (positions == p_positions.end()) {
                    return;
                }

                for (const size_t position : positions->second) {
                    if (visitor(definitions[position])) {
                        return;
                    }
                }
            }

        public:
            /// The first definition with this name for which the condition is true. Returns nullptr if there is none.
            auto find(auto &definitions, const cstring &name, const auto &condition) {
                decltype(std::addressof(definitions.front())) found_definition = nullptr;

                visit(definitions, name, [&found_definition, &condition](auto &definition) {
                    if (condition(definition)) {
                        found_definition = std::addressof(definition);
                    }

                    return found_definition != nullptr;
                });

                return found_definition;
            }

            /// The first definition with this name. Returns nullptr if there is none.
            auto find(auto &definitions, const cstring &name) {
                return find(definitions, name, [](const auto &) { return true; });
            }

            /// All definitions with this name for which the condition is true, in the order of the list.
            auto find_all(auto &definitions, const cstring &name, const auto &condition) {
                std::vector<decltype(std::addressof(definitions.front()))> found_definitions;

                visit(definitions, name, [&found_definitions, &condition](auto &definition) {
                    if (condition(definition)) {
                        found_definitions.push_back(std::addressof(definition));
                    }

                    return false;
                });

                return found_definitions;
            }

            /// All definitions with this name, in the order of the list.
            auto find_all(auto &definitions, const cstring &name) {
                return find_all(definitions, name, [](const auto &) { return true; });
            }

            /// Leaves out the definitions from the given index on, because they cannot be found any more. They stay in the list.
            void leave_out_from(const auto &definitions, const size_t index) {
                //a short list has no table. If it grows, the condition of the owner leaves them out.
                if (p_known_count == 0) {
                    return;
                }

                add_names_before(definitions, index);

                for (size_t position = index; position < p_known_count; ++position) {
                    const auto positions = p_positions.find(definitions[position].name.to_std_string_view());

                    while (positions != p_positions.end() && !positions->second.empty() && positions->second.back() >= index) {
                        positions->second.pop_back();
                    }
                }

                p_known_count = definitions.size();
            }

            /// Must be called if the list is emptied.
            void clear() {
                p_positions.clear();
                p_known_count = 0;
            }
    };
} // shade

#endif //SHADE_NAME_TABLE_HPP
