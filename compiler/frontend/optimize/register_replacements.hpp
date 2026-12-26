//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REGISTER_REPLACEMENTS_HPP
#define SHADE_REGISTER_REPLACEMENTS_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The registers of which every use must become the use of another one.
    class register_replacements {
        private:
            /// With the number of the old register as the index. A register that is not replaced has its own number.
            std::vector<register_number> p_values;
            bool p_is_empty = true;

        public:
            explicit register_replacements(size_t register_count);

            void add(register_number value, register_number new_value);

            /// The register to use instead, or the register itself. A new register can be replaced as well.
            [[nodiscard]] register_number get(register_number value) const;

            /// Replaces all uses. The instructions that gave the old registers their values remain.
            void apply(bytecode_function &function) const;
    };
} // shade

#endif //SHADE_REGISTER_REPLACEMENTS_HPP
