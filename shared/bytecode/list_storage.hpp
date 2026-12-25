//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_LIST_STORAGE_HPP
#define SHADE_LIST_STORAGE_HPP

#include <iterator>
#include <tuple>
#include <utility>
#include <vector>

#include "bytecode_block.hpp"
#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "bytecode_type.hpp"
#include "instruction.hpp"

namespace shade {
    /// Keeps the memory of the lists of a complete function, for the functions after it. See /docs/compiler/code-generation/code-organisation.md#memory-of-the-lists.
    class list_storage {
        private:
            template <typename... types>
            using empty_lists = std::tuple<std::vector<std::vector<types>>...>;

            /// The empty lists, for each type of value.
            empty_lists<instruction, bytecode_block, register_number, bytecode_type, block_target, bytecode_position, stack_slot> p_lists;

            template <typename type>
            std::vector<std::vector<type>> &get_lists() {
                return std::get<std::vector<std::vector<type>>>(p_lists);
            }

        public:
            /// Gives an empty list the memory of an earlier one, if there is any.
            template <typename type>
            void take(std::vector<type> &list) {
                auto &lists = get_lists<type>();

                if (!lists.empty()) {
                    list = std::move(lists.back());
                    lists.pop_back();
                }
            }

            /// Gives a complete list exactly the memory that it needs, and keeps its own memory for another one.
            template <typename type>
            void finish(std::vector<type> &list) {
                //without memory, it would only be in front of a list that has some
                if (list.capacity() == 0) {
                    return;
                }

                std::vector<type> complete_list(std::make_move_iterator(list.begin()), std::make_move_iterator(list.end()));
                list.clear();
                get_lists<type>().push_back(std::move(list));
                list = std::move(complete_list);
            }
    };
} // shade

#endif //SHADE_LIST_STORAGE_HPP
