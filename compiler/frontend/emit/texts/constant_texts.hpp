//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CONSTANT_TEXTS_HPP
#define SHADE_CONSTANT_TEXTS_HPP

#include <string>
#include <string_view>
#include <unordered_map>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// The texts that are known during compilation. The program contains each different one once.
    class constant_texts {
        private:
            bytecode_program &p_program;
            std::unordered_map<std::string, data_number> p_numbers;

        public:
            explicit constant_texts(bytecode_program &program);

            /// The place of the text in the constant data. Adds it if it is new.
            data_number get_number(std::string_view text);
    };
} // shade

#endif //SHADE_CONSTANT_TEXTS_HPP
