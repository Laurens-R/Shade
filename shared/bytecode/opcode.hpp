//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_OPCODE_HPP
#define SHADE_OPCODE_HPP

#include <cstddef>
#include <cstdint>

namespace shade {
    /// All instructions, in the order of their domains. Their properties are in the class of each domain, such as `integer_instructions`. See /docs/compiler/code-generation/bytecode.md#instructions.
    enum class opcode : uint8_t {
        //constants and addresses, see constant_instructions
        constant,
        slot_address,
        variable_address,
        data_address,
        function_address,
        offset_address,
        element_address,

        //memory, see memory_instructions
        load,
        store,
        copy_memory,
        clear_memory,

        //integers, see integer_instructions
        add,
        subtract,
        multiply,
        negate,
        divide_signed,
        divide_unsigned,
        remainder_signed,
        remainder_unsigned,
        bitwise_and,
        bitwise_or,
        bitwise_xor,
        bitwise_not,
        shift_left,
        shift_right_signed,
        shift_right_unsigned,

        //floating point, see float_instructions
        float_add,
        float_subtract,
        float_multiply,
        float_divide,
        float_remainder,
        float_negate,

        //comparisons, see comparison_instructions
        equal,
        not_equal,
        less_signed,
        less_equal_signed,
        less_unsigned,
        less_equal_unsigned,
        float_equal,
        float_not_equal,
        float_less,
        float_less_equal,
        logical_not,
        select,

        //conversions, see conversion_instructions
        extend_signed,
        extend_unsigned,
        truncate,
        signed_to_float,
        unsigned_to_float,
        float_to_signed,
        float_to_unsigned,
        float_extend,
        float_truncate,
        integer_to_address,

        //checks, see check_instructions
        check_null,
        check_bounds,
        check_divisor,
        check,

        //calls, see call_instructions
        call,
        call_address,
        call_external,
        call_runtime,

        //the end of a block, see block_end_instructions
        jump,
        branch,
        return_values,
        exit
    };

    inline constexpr size_t opcode_count = static_cast<size_t>(opcode::exit) + 1;
} // shade

#endif //SHADE_OPCODE_HPP
