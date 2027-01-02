//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "address_steps.hpp"

#include <utility>

#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../integer_bits.hpp"

namespace shade {
    namespace {
        /// Keeps only steps that are small enough to be multiplied with each other. A larger one is not needed in practice.
        std::optional<int64_t> limit(const int64_t step) {
            return std::in_range<int32_t>(step) ? std::optional(step) : std::nullopt;
        }

        std::optional<int64_t> multiply(const std::optional<int64_t> step, const int64_t factor) {
            return step && limit(factor) ? limit(*step * factor) : std::nullopt;
        }

        std::optional<int64_t> add(const std::optional<int64_t> first, const std::optional<int64_t> second) {
            return first && second ? limit(*first + *second) : std::nullopt;
        }
    }

    address_steps::address_steps(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions) : p_function(function), p_loops(loops), p_counted(counted), p_definitions(definitions) {
    }

    std::optional<uint64_t> address_steps::find_constant(const register_number value) const {
        const auto *const definition = p_definitions.get(value);

        return definition != nullptr && definition->operation == opcode::constant ? std::optional(definition->fixed_value) : std::nullopt;
    }

    std::optional<int64_t> address_steps::find_step(const register_number value, const size_t loop, size_t &room) const {
        if (p_loops.is_from_before(loop, value)) {
            return 0;
        }

        if (room == 0) {
            return std::nullopt;
        }

        --room;
        const auto *const definition = p_definitions.get(value);

        if (definition == nullptr) {
            const auto *const counted = p_counted.find_by_counter(p_loops, value);

            if (counted == nullptr) {
                return std::nullopt;
            }

            //the counter of a loop inside this one starts at the same value in each round, or moves with its start
            return counted == p_counted.get(loop) ? limit(counted->step) : find_step(counted->start, loop, room);
        }

        const auto operands = p_function.get_operands(*definition);

        switch (definition->operation) {
            case opcode::constant:
            case opcode::slot_address:
            case opcode::variable_address:
            case opcode::data_address:
                return 0;
            case opcode::offset_address:
            case opcode::extend_signed:
            case opcode::extend_unsigned:
                return find_step(operands[0], loop, room);
            case opcode::element_address:
                return add(find_step(operands[0], loop, room), multiply(find_step(operands[1], loop, room), static_cast<int64_t>(definition->fixed_value)));
            case opcode::add:
                return add(find_step(operands[0], loop, room), find_step(operands[1], loop, room));
            case opcode::subtract:
                return add(find_step(operands[0], loop, room), multiply(find_step(operands[1], loop, room), -1));
            case opcode::multiply: {
                const auto factor = find_constant(operands[1]);

                return factor ? multiply(find_step(operands[0], loop, room), read_signed(*factor, definition->type)) : std::nullopt;
            }
            default:
                return std::nullopt;
        }
    }

    std::optional<int64_t> address_steps::get_step(const register_number address, const size_t loop) const {
        size_t room = limits::maximum_address_calculations;

        return find_step(address, loop, room);
    }
} // shade
