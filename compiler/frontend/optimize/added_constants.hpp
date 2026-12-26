//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ADDED_CONSTANTS_HPP
#define SHADE_ADDED_CONSTANTS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    /// Constants that a pass needs. They are placed at the start of the function, so that every block can use them. That costs nothing, because the backend uses the value directly.
    class added_constants {
        private:
            bytecode_function &p_function;
            /// For each type the register of each value.
            std::array<std::unordered_map<uint64_t, register_number>, static_cast<size_t>(bytecode_type::address) + 1> p_registers;

        public:
            explicit added_constants(bytecode_function &function);

            /// The register exists immediately, but only gets its value in `insert`.
            register_number get(bytecode_type type, uint64_t value);

            /// Adds the instructions. Must be called once, after the last use of `register_definitions`.
            void insert();
    };
} // shade

#endif //SHADE_ADDED_CONSTANTS_HPP
