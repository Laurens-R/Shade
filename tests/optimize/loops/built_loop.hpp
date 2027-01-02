//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_BUILT_LOOP_HPP
#define SHADE_BUILT_LOOP_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>

#include <compiler/frontend/optimize/loops/counted_loops.hpp>
#include <compiler/frontend/optimize/loops/loop_structure.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

struct loop_header {
    shade::register_number start = shade::no_register;
    shade::register_number limit = shade::no_register;
    uint64_t step = 1;
    bool is_signed = true;
    /// Adds instructions before the condition.
    std::function<void()> add_first_code = nullptr;
};

/// Adds a loop to the current block, as the emitter does for a `for`, and continues after it. The code of a round gets the counter.
inline void add_loop(shade::function_builder &builder, const loop_header &header, const std::function<void(shade::register_number)> &add_round) {
    const auto type = builder.get_type(header.start);
    const auto first_block = builder.add_block({type});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto counter = builder.get_parameter(first_block, 0);
    builder.block_ends.jump(first_block, {header.start});

    builder.set_block(first_block);

    if (header.add_first_code) {
        header.add_first_code();
    }

    builder.block_ends.branch(header.is_signed ? builder.comparisons.less_signed(counter, header.limit) : builder.comparisons.less_unsigned(counter, header.limit), {body}, {end});

    builder.set_block(body);
    add_round(counter);

    if (!builder.is_block_ended()) {
        builder.block_ends.jump(first_block, {builder.integers.add(counter, builder.constants.integer(type, header.step))});
    }

    builder.set_block(end);
}

/// How many instructions of this kind the function has.
inline size_t count_instructions(const shade::bytecode_function &function, const shade::opcode operation) {
    size_t count = 0;

    for (const auto &block : function.blocks) {
        count += static_cast<size_t>(std::ranges::count(block.instructions, operation, &shade::instruction::operation));
    }

    return count;
}

/// Runs a class that changes the loops of a function.
inline void change_loops(shade::bytecode_function &function, const std::function<void(shade::bytecode_function &, shade::loop_structure &, const shade::counted_loops &)> &change) {
    shade::loop_structure loops(function, std::numeric_limits<size_t>::max());
    const shade::counted_loops counted(function, loops);
    change(function, loops, counted);
}

#endif //SHADE_BUILT_LOOP_HPP
