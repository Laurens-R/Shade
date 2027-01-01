//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_VALUE_CONTEXT_HPP
#define SHADE_VALUE_CONTEXT_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../added_constants.hpp"
#include "../register_definitions.hpp"
#include "../register_replacements.hpp"

namespace shade {
    /// What the classes that simplify one instruction know, and how they change it. An instruction only changes in its own place, so none of them moves.
    class value_context {
        private:
            bytecode_program &p_program;
            bytecode_function &p_function;
            const register_definitions p_definitions;
            register_replacements p_replacements;
            added_constants p_constants;
            size_t p_room;

        public:
            value_context(bytecode_program &program, bytecode_function &function, size_t room);

            [[nodiscard]] const bytecode_program &get_program() const;

            [[nodiscard]] bytecode_type get_type(register_number value) const;

            /// The instruction that gives the register its value, or `nullptr`.
            [[nodiscard]] const instruction *get_definition(register_number value) const;

            [[nodiscard]] std::optional<uint64_t> find_constant(register_number value) const;

            /// Must be called before the instruction is simplified.
            void update_operands(const instruction &instruction);

            [[nodiscard]] std::span<const register_number> get_operands(const instruction &instruction) const;

            void set_operands(instruction &instruction, std::span<const register_number> operands);

            void make_constant(instruction &instruction, bytecode_type type, uint64_t value) const;

            /// Makes a `simd_constant` with the same number for every element.
            void make_repeated_constant(instruction &instruction, bytecode_type type, uint64_t value) const;

            /// Every use of the result becomes a use of the value. The instruction itself is then without a use, and is removed by `unused_code_remover`.
            void replace_result(const instruction &instruction, register_number value);

            /// Empty if the function would become too large.
            std::optional<register_number> add_constant(bytecode_type type, uint64_t value);

            void finish();
    };
} // shade

#endif //SHADE_VALUE_CONTEXT_HPP
