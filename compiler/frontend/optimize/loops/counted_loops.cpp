//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "counted_loops.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../integer_bits.hpp"

namespace shade {
    namespace {
        /// The value of a constant, if it fits in a signed number.
        std::optional<int64_t> find_constant(const register_definitions &definitions, const register_number value, const bool is_signed) {
            const auto *const definition = definitions.get(value);

            if (definition == nullptr || definition->operation != opcode::constant) {
                return std::nullopt;
            }

            if (is_signed) {
                return read_signed(definition->fixed_value, definition->type);
            }

            return std::in_range<int64_t>(definition->fixed_value) ? std::optional(static_cast<int64_t>(definition->fixed_value)) : std::nullopt;
        }

        /// The constant that is added to the counter for the next round, if that is more than 0.
        std::optional<int64_t> find_step(const bytecode_function &function, const register_definitions &definitions, const register_number counter, const register_number next_counter) {
            const auto *const definition = definitions.get(next_counter);

            if (definition == nullptr || definition->operation != opcode::add) {
                return std::nullopt;
            }

            const auto operands = function.get_operands(*definition);

            if (operands[0] != counter && operands[1] != counter) {
                return std::nullopt;
            }

            const auto step = find_constant(definitions, operands[0] == counter ? operands[1] : operands[0], true);

            return step && *step > 0 ? step : std::nullopt;
        }

        /// Whether the counter stays within its type, also after the last round.
        bool never_wraps_around(const counted_loop &loop) {
            if (loop.step == 1) {
                return true;
            }

            const auto round_count = loop.get_round_count();

            if (!round_count) {
                return false;
            }

            if (*round_count == 0) {
                return true;
            }

            const auto distance = static_cast<uint64_t>(*loop.limit_value) - static_cast<uint64_t>(*loop.start_value);
            const auto last_distance = (*round_count - 1) * static_cast<uint64_t>(loop.step);
            const auto distance_past_limit = static_cast<uint64_t>(loop.step) - (distance - last_distance);
            //a larger unsigned counter is not needed in practice
            const auto room = static_cast<uint64_t>(get_largest_signed(loop.type)) - static_cast<uint64_t>(*loop.limit_value);

            return *loop.limit_value <= get_largest_signed(loop.type) && distance_past_limit <= room;
        }
    }

    std::optional<uint64_t> counted_loop::get_round_count() const {
        if (!start_value || !limit_value) {
            return std::nullopt;
        }

        if (*start_value >= *limit_value) {
            return 0;
        }

        const auto distance = static_cast<uint64_t>(*limit_value) - static_cast<uint64_t>(*start_value);

        return (distance - 1) / static_cast<uint64_t>(step) + 1;
    }

    counted_loops::counted_loops(const bytecode_function &function, const loop_structure &loops) {
        const register_definitions definitions(function);
        p_loops.reserve(loops.get_loops().size());

        for (size_t index = 0; index < loops.get_loops().size(); ++index) {
            p_loops.push_back(find_loop(function, loops, definitions, index));
        }
    }

    std::optional<counted_loop> counted_loops::find_loop(const bytecode_function &function, const loop_structure &loops, const register_definitions &definitions, const size_t loop_index) {
        const auto &loop = loops.get_loops()[loop_index];

        if (!loop.entering_block || loop.returning_blocks.size() != 1) {
            return std::nullopt;
        }

        const auto &[parameters, instructions] = function.blocks[get_index(loop.first_block)];

        if (instructions.back().operation != opcode::branch) {
            return std::nullopt;
        }

        const auto *const comparison = definitions.get(function.get_operands(instructions.back())[0]);

        if (comparison == nullptr || (comparison->operation != opcode::less_signed && comparison->operation != opcode::less_unsigned)) {
            return std::nullopt;
        }

        const auto operands = function.get_operands(*comparison);
        const auto parameter = std::ranges::find(parameters, operands[0]);
        const auto targets = get_targets(function, instructions.back());

        if (parameter == parameters.end() || !loops.contains(loop_index, targets[0].block) || loops.contains(loop_index, targets[1].block)) {
            return std::nullopt;
        }

        const auto returning_targets = get_targets(function, function.blocks[get_index(loop.returning_blocks[0])].instructions.back());

        if (std::ranges::count(returning_targets, loop.first_block, &block_target::block) != 1) {
            return std::nullopt;
        }

        counted_loop result{.counter = *parameter, .counter_index = static_cast<size_t>(parameter - parameters.begin()), .type = comparison->type, .is_signed = comparison->operation == opcode::less_signed, .limit = operands[1], .body = targets[0].block, .end = targets[1].block};

        const auto returning_target = std::ranges::find(returning_targets, loop.first_block, &block_target::block);
        const auto entering_target = get_targets(function, function.blocks[get_index(*loop.entering_block)].instructions.back())[0];
        const auto step = find_step(function, definitions, result.counter, function.get_arguments(*returning_target)[result.counter_index]);

        result.start = function.get_arguments(entering_target)[result.counter_index];
        result.start_value = find_constant(definitions, result.start, result.is_signed);
        result.limit_value = find_constant(definitions, result.limit, result.is_signed);

        if (!step || (!result.limit_value && !loops.is_from_before(loop_index, result.limit))) {
            return std::nullopt;
        }

        result.step = *step;

        return never_wraps_around(result) ? std::optional(result) : std::nullopt;
    }

    const counted_loop *counted_loops::get(const size_t loop) const {
        return p_loops[loop] ? &*p_loops[loop] : nullptr;
    }

    const counted_loop *counted_loops::find_by_counter(const loop_structure &loops, const register_number value) const {
        const auto block = loops.get_block(value);
        const auto loop = loops.find_innermost_loop(block);

        //the first block of a loop is never the first one of a smaller loop
        if (!loop || loops.get_loops()[*loop].first_block != block) {
            return nullptr;
        }

        const auto *const counted = get(*loop);

        return counted != nullptr && counted->counter == value ? counted : nullptr;
    }
} // shade
