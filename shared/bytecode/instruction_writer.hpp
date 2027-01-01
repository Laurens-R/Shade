//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INSTRUCTION_WRITER_HPP
#define SHADE_INSTRUCTION_WRITER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "bytecode_program.hpp"
#include "bytecode_type.hpp"
#include "function_signature.hpp"
#include "instruction.hpp"

namespace shade {
    /// A block to continue with, and the values for its parameters.
    struct jump_target {
        block_number block{};
        std::vector<register_number> arguments;
    };

    /// Adds instructions to a function, and gives out the numbers of registers. Only used by the domains and by `function_builder`.
    class instruction_writer {
        private:
            bytecode_program &p_program;
            function_number p_function;
            block_number p_block{};
            /// Where the next instruction goes in the block. Empty for its end.
            std::optional<size_t> p_instruction_index;
            bytecode_position p_position;

            /// The number of the current position. Uses the last one again if it is the same.
            position_number add_position();

            void append(instruction instruction, std::span<const register_number> operands);

        public:
            /// The function must be in the program already. Its number is kept, because functions can be added while this one is filled.
            instruction_writer(bytecode_program &program, function_number function);

            [[nodiscard]] const bytecode_program &get_program() const;
            [[nodiscard]] bytecode_function &get_function() const;

            /// The block that the next instructions are added to.
            [[nodiscard]] block_number get_block() const;
            void set_block(block_number block);
            /// The next instructions go before this one of the block, or to its end if it is empty.
            void set_instruction_index(std::optional<size_t> instruction_index);
            [[nodiscard]] std::optional<size_t> get_instruction_index() const;

            /// The position of the next instructions. Only stored for an instruction that needs one.
            void set_position(const bytecode_position &position);

            /// Returns the number of an equal signature if the program has one already.
            signature_number add_signature(const function_signature &signature);

            /// Returns the number of an equal row if the program has one already.
            simd_data_number add_simd_data(std::span<const uint8_t> row);

            [[nodiscard]] bytecode_type get_type(register_number value) const;
            register_number add_register(bytecode_type type);

            void write(const instruction &instruction, std::span<const register_number> operands);
            register_number write_with_result(instruction instruction, std::span<const register_number> operands, bytecode_type result_type);
            std::vector<register_number> write_with_results(instruction instruction, std::span<const register_number> operands, const std::vector<bytecode_type> &result_types);

            /// For an instruction that ends a block. Fills in its `reference`.
            void write_with_targets(instruction instruction, std::span<const register_number> operands, std::span<const jump_target> targets);
    };
} // shade

#endif //SHADE_INSTRUCTION_WRITER_HPP
