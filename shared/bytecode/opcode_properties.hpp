//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_OPCODE_PROPERTIES_HPP
#define SHADE_OPCODE_PROPERTIES_HPP

#include <cstdint>
#include <optional>
#include <string_view>

#include "instruction_effect.hpp"
#include "opcode.hpp"

namespace shade {
    /// What the field `reference` of an instruction refers to.
    enum class reference_kind : uint8_t {
        none,
        slot,
        variable,
        data,
        function,
        external_function,
        signature,
        simd_data,
        runtime_function,
        /// A `runtime_error_kind`.
        error
    };

    enum class result_rule : uint8_t {
        none,
        one,
        /// As many as the signature of the function that is called.
        by_signature
    };

    /// What every part of the code generation has to know about an instruction. Each domain has a table with these.
    struct opcode_properties {
        opcode operation;
        std::string_view name;
        /// Empty if it differs for each instruction, as for a call.
        std::optional<uint8_t> operand_count;
        result_rule results = result_rule::none;
        reference_kind reference = reference_kind::none;
        /// The place of the fixed value among the operands in the text of the bytecode. Empty if there is no fixed value.
        std::optional<uint8_t> fixed_value_index = std::nullopt;
        /// The number of blocks that it can continue with.
        uint8_t target_count = 0;
        /// Whether the field `type` of the instruction is used.
        bool has_type = false;
        bool needs_position = false;
        /// That of a `call_runtime` depends on the function.
        instruction_effect effect = instruction_effect::none;
    };
} // shade

#endif //SHADE_OPCODE_PROPERTIES_HPP
