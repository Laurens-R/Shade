//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_FUNCTION_HPP
#define SHADE_BYTECODE_FUNCTION_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "bytecode_block.hpp"
#include "bytecode_number.hpp"
#include "bytecode_type.hpp"
#include "c_value_type.hpp"
#include "function_signature.hpp"
#include "instruction.hpp"

namespace shade {
    /// A place on the stack that exists until the function ends.
    struct stack_slot {
        size_t size = 0;
        size_t alignment = 1;

        bool operator==(const stack_slot &) const = default;
    };

    /// A place in the source, for a runtime error.
    struct bytecode_position {
        file_number file{};
        uint32_t line = 0;

        bool operator==(const bytecode_position &) const = default;
    };

    /// A function in the bytecode. Use `function_builder` to fill it. See /docs/compiler/code-generation/bytecode.md#functions.
    struct bytecode_function {
        std::string name;
        function_signature signature;
        std::vector<stack_slot> slots;
        /// The function starts at the first one.
        std::vector<bytecode_block> blocks;
        /// The type of each register, with its number as the index.
        std::vector<bytecode_type> register_types;
        /// The operands of all instructions, and the arguments of all targets.
        std::vector<register_number> operands;
        std::vector<block_target> targets;
        std::vector<bytecode_position> positions;
        /// What C receives for the variable arguments of all calls. The fixed value of a `call_external` is the place of its first one.
        std::vector<c_value_type> variable_argument_types;
        /// Whether the errors of its checks and its external calls have the position of the call of this function. See /docs/compiler/code-generation/functions-as-values.md#position-of-an-error.
        bool reports_at_caller = false;
        /// Whether the function has the attribute `@macro`. Only the optimizer uses it, see /docs/compiler/optimizer.md#macros.
        bool is_macro = false;
        /// Whether a release build must keep the function, because it or something that uses it has the attribute `@preserve`. Only the optimizer uses it, see /docs/compiler/optimizer.md#7-functions-without-a-use.
        bool is_preserved = false;

        bool operator==(const bytecode_function &) const = default;

        [[nodiscard]] std::span<const register_number> get_operands(const instruction &instruction) const {
            return std::span(operands).subspan(instruction.first_operand, instruction.operand_count);
        }

        [[nodiscard]] std::span<const register_number> get_arguments(const block_target &target) const {
            return std::span(operands).subspan(target.first_argument, target.argument_count);
        }
    };
} // shade

#endif //SHADE_BYTECODE_FUNCTION_HPP
