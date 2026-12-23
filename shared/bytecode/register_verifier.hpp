//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REGISTER_VERIFIER_HPP
#define SHADE_REGISTER_VERIFIER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include "block_dominance.hpp"
#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "verification_error.hpp"

namespace shade {
    /// Checks whether each register gets a value exactly once, and before every use on every path. See /docs/compiler/code-generation/bytecode.md#verification.
    class register_verifier {
        private:
            /// The place where a register gets its value.
            struct value_place {
                block_number block{};
                /// The first instruction of the block that can use the value.
                size_t first_use_index = 0;
            };

            const bytecode_function &p_function;
            block_dominance p_dominance;
            /// The place for each register, with its number as the index. Empty if none has been found yet.
            std::vector<std::optional<value_place>> p_value_places;

            explicit register_verifier(const bytecode_function &function);

            /// Returns false if the register has a value already.
            bool add_value(register_number value, const value_place &place);

            /// Finds the place where each register gets its value.
            std::optional<verification_error> add_values();
            std::optional<verification_error> add_values_of_block(block_number block);

            [[nodiscard]] bool has_value(register_number value, block_number block, size_t instruction_index) const;
            [[nodiscard]] std::optional<verification_error> check_uses(block_number block, size_t instruction_index) const;

        public:
            /// Returns the first error. The blocks and the instructions must be correct, see `block_verifier` and `instruction_verifier`.
            static std::optional<verification_error> find_error(const bytecode_function &function);
    };
} // shade

#endif //SHADE_REGISTER_VERIFIER_HPP
