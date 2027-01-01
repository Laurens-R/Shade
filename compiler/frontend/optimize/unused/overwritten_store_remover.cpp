//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "overwritten_store_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <limits>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../instruction_effects.hpp"
#include "../instruction_removals.hpp"

namespace shade {
    namespace {
        bool has_write(const bytecode_block &block) {
            return std::ranges::any_of(block.instructions, [](const instruction &instruction) {
                return get_effect(instruction) == instruction_effect::writes_memory;
            });
        }
    }

    overwritten_store_remover::overwritten_store_remover(const bytecode_function &function, const register_definitions &definitions) : p_places(function, definitions) {
        //there can be one more until the oldest one is forgotten
        p_ranges.reserve(limits::maximum_overwritten_ranges + 1);
    }

    std::optional<overwritten_store_remover::overwritten_range> overwritten_store_remover::find_range(const memory_place &place) {
        constexpr auto largest_distance = static_cast<uint64_t>(std::numeric_limits<int64_t>::max());

        //an offset in front of the start is a very large number, for which the subtraction wraps around to the right result
        if (!place.size || *place.size > largest_distance - place.offset) {
            return std::nullopt;
        }

        return overwritten_range{.base = place.base, .start = place.start, .first = static_cast<int64_t>(place.offset), .end = static_cast<int64_t>(place.offset + *place.size)};
    }

    bool overwritten_store_remover::is_overwritten(const overwritten_range &range) const {
        //a write of 0 bytes does nothing
        return range.first == range.end || std::ranges::any_of(p_ranges, [&](const overwritten_range &other) {
            return other.start == range.start && other.first <= range.first && range.end <= other.end;
        });
    }

    void overwritten_store_remover::forget_oldest() {
        //each instruction is compared with all of them, so their number is limited
        if (p_ranges.size() > limits::maximum_overwritten_ranges) {
            p_ranges.erase(p_ranges.begin());
        }
    }

    void overwritten_store_remover::add(overwritten_range range) {
        std::erase_if(p_ranges, [&](const overwritten_range &other) {
            if (other.start != range.start || other.end < range.first || range.end < other.first) {
                return false;
            }

            range.first = std::min(range.first, other.first);
            range.end = std::max(range.end, other.end);

            return true;
        });

        p_ranges.push_back(range);
        forget_oldest();
    }

    bool overwritten_store_remover::can_read(const memory_place &place, const std::optional<overwritten_range> &read, const overwritten_range &range) const {
        if (range.start != place.start) {
            return !p_places.are_separate(range.base, place.base);
        }

        return !read || (read->first < range.end && range.first < read->end);
    }

    void overwritten_store_remover::forget_read_bytes(const memory_place &place) {
        const auto read = find_range(place);

        for (auto position = p_ranges.begin(); position != p_ranges.end();) {
            if (!can_read(place, read, *position)) {
                ++position;
                continue;
            }

            const auto range = *position;
            position = p_ranges.erase(position);

            if (range.start != place.start || !read) {
                continue;
            }

            //what is left gets the place of the range, because it is as old
            if (range.first < read->first) {
                position = std::next(p_ranges.insert(position, {.base = range.base, .start = range.start, .first = range.first, .end = read->first}));
            }

            if (read->end < range.end) {
                position = std::next(p_ranges.insert(position, {.base = range.base, .start = range.start, .first = read->end, .end = range.end}));
            }
        }

        forget_oldest();
    }

    bool overwritten_store_remover::can_remove_write(const instruction &instruction) {
        const auto written = find_range(p_places.get_written_place(instruction));

        if (written && is_overwritten(*written)) {
            return true;
        }

        if (written) {
            add(*written);
        }

        //the source is read before the target is written, so this is also right if the two overlap
        if (instruction.operation == opcode::copy_memory) {
            forget_read_bytes(p_places.get_read_place(instruction));
        }

        return false;
    }

    bool overwritten_store_remover::can_remove(const instruction &instruction) {
        switch (get_effect(instruction)) {
            case instruction_effect::none:
                return false;
            case instruction_effect::writes_memory:
                return can_remove_write(instruction);
            case instruction_effect::reads_memory:
                if (instruction.operation == opcode::load) {
                    forget_read_bytes(p_places.get_read_place(instruction));
                    return false;
                }

                break;
            case instruction_effect::can_fail:
            case instruction_effect::calls:
            case instruction_effect::ends_block:
                break;
        }

        //anything can be read: by the host after an error, by the called function, or by the code after the block
        p_ranges.clear();

        return false;
    }

    void overwritten_store_remover::run(bytecode_function &function) {
        if (std::ranges::none_of(function.blocks, has_write)) {
            return;
        }

        const register_definitions definitions(function);
        overwritten_store_remover remover(function, definitions);
        instruction_removals removals(function);

        for (size_t number = 0; number < function.blocks.size(); ++number) {
            const auto &instructions = function.blocks[number].instructions;

            for (size_t index = instructions.size(); index-- > 0;) {
                if (remover.can_remove(instructions[index])) {
                    removals.add(create_number<block_number>(number), index);
                }
            }
        }

        removals.apply(function);
    }
} // shade
