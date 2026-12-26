//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_function_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

#include "../function_references.hpp"

namespace shade {
    namespace {
        std::vector<bool> find_used_functions(bytecode_program &program) {
            std::vector<bool> is_used(program.functions.size(), false);
            std::vector<function_number> new_functions;

            const auto add_function = [&](const function_number function) {
                if (!is_used[get_index(function)]) {
                    is_used[get_index(function)] = true;
                    new_functions.push_back(function);
                }
            };

            for_each_needed_function(program, add_function);

            while (!new_functions.empty()) {
                const auto function = new_functions.back();
                new_functions.pop_back();
                for_each_called_function(program.functions[get_index(function)], add_function);
            }

            return is_used;
        }
    }

    void unused_function_remover::run(bytecode_program &program) {
        const auto is_used = find_used_functions(program);

        if (!std::ranges::contains(is_used, false)) {
            return;
        }

        std::vector<function_number> new_numbers(program.functions.size());
        std::vector<bytecode_function> functions;

        for (size_t index = 0; index < is_used.size(); ++index) {
            if (is_used[index]) {
                new_numbers[index] = create_number<function_number>(functions.size());
                functions.push_back(std::move(program.functions[index]));
            }
        }

        program.functions = std::move(functions);

        const auto update_number = [&new_numbers](function_number &function) {
            function = new_numbers[get_index(function)];
        };

        for (auto &function : program.functions) {
            for_each_called_function(function, update_number);
        }

        for_each_needed_function(program, update_number);

        //these are not needed by anything else than their calls
        for (auto *const function : {&program.share_text_function, &program.release_text_function}) {
            if (*function && !is_used[get_index(**function)]) {
                function->reset();
            } else if (*function) {
                update_number(**function);
            }
        }
    }
} // shade
