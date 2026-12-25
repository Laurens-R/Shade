//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "constant_texts.hpp"

namespace shade {
    constant_texts::constant_texts(bytecode_program &program) : p_program(program) {
    }

    data_number constant_texts::get_number(const std::string_view text) {
        const auto [number, is_new] = p_numbers.try_emplace(std::string(text), create_number<data_number>(p_program.constant_data.size()));

        if (is_new) {
            p_program.constant_data.emplace_back(text);
        }

        return number->second;
    }
} // shade
