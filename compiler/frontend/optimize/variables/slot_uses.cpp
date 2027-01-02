//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "slot_uses.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/simd_shape.hpp>

namespace shade {
    namespace {
        bool uses_memory(const opcode operation) {
            return operation == opcode::load || operation == opcode::store || operation == opcode::clear_memory;
        }
    }

    std::optional<uint32_t> slot_part::find_element(const uint64_t element_offset, const bytecode_type element_type) const {
        if (!is_simd(type) || get_simd_shape(type).element != element_type || element_offset < offset || element_offset >= get_end()) {
            return std::nullopt;
        }

        const uint64_t distance = element_offset - offset;
        const size_t size = get_size(element_type);

        return distance % size == 0 ? std::optional(static_cast<uint32_t>(distance / size)) : std::nullopt;
    }

    slot_uses::slot_uses(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_places(function, definitions), p_is_removable(p_places.find_separate_slots(false)), p_first_parts(function.slots.size() + 1, 0) {
        find_parts();
    }

    std::optional<slot_range> slot_uses::find_place(const instruction &instruction) const {
        if (!uses_memory(instruction.operation)) {
            return std::nullopt;
        }

        const auto operands = p_function.get_operands(instruction);

        if (instruction.operation != opcode::clear_memory) {
            return p_places.find(operands[0], instruction.fixed_value, get_size(instruction.type));
        }

        const auto size = p_places.find_constant(operands[1]);

        return size ? p_places.find(operands[0], 0, *size) : std::nullopt;
    }

    void slot_uses::remove_elements() {
        std::vector<slot_part> simd_parts;
        std::ranges::copy_if(p_parts, std::back_inserter(simd_parts), [](const slot_part &part) { return is_simd(part.type); });

        if (simd_parts.empty()) {
            return;
        }

        std::erase_if(p_parts, [&simd_parts](const slot_part &part) {
            //the last one that does not start after it
            const auto next = std::ranges::upper_bound(simd_parts, std::pair(part.slot, part.offset), {}, [](const slot_part &simd_part) { return std::pair(simd_part.slot, simd_part.offset); });

            return next != simd_parts.begin() && std::prev(next)->slot == part.slot && std::prev(next)->find_element(part.offset, part.type);
        });
    }

    void slot_uses::find_parts() {
        std::vector<slot_range> cleared_places;

        for (const auto &block : p_function.blocks) {
            for (const auto &instruction : block.instructions) {
                const auto place = find_place(instruction);

                if (!place || !p_is_removable[place->slot]) {
                    continue;
                }

                //code after a check that always fails can use a place outside the slot
                if (!p_places.is_inside_slot(*place)) {
                    p_is_removable[place->slot] = false;
                } else if (instruction.operation == opcode::clear_memory) {
                    cleared_places.push_back(*place);
                } else {
                    p_parts.push_back({.slot = place->slot, .offset = place->offset, .type = instruction.type});
                }
            }
        }

        std::ranges::sort(p_parts);
        const auto repeated_parts = std::ranges::unique(p_parts);
        p_parts.erase(repeated_parts.begin(), repeated_parts.end());
        remove_elements();

        for (size_t index = 1; index < p_parts.size(); ++index) {
            if (p_parts[index].slot == p_parts[index - 1].slot && p_parts[index].offset < p_parts[index - 1].get_end()) {
                p_is_removable[p_parts[index].slot] = false;
            }
        }

        //whether the place is after the start of a part and before its end
        const auto is_inside_part = [this](const size_t slot, const uint64_t offset) {
            const auto next = std::ranges::lower_bound(p_parts, slot_part{.slot = slot, .offset = offset});

            return next != p_parts.begin() && std::prev(next)->slot == slot && std::prev(next)->get_end() > offset;
        };

        for (const auto &place : cleared_places) {
            if (is_inside_part(place.slot, place.offset) || is_inside_part(place.slot, place.offset + place.size)) {
                p_is_removable[place.slot] = false;
            }
        }

        std::erase_if(p_parts, [this](const slot_part &part) {
            return !p_is_removable[part.slot];
        });

        for (const auto &part : p_parts) {
            ++p_first_parts[part.slot + 1];
        }

        for (size_t index = 1; index < p_first_parts.size(); ++index) {
            p_first_parts[index] += p_first_parts[index - 1];
        }
    }

    std::span<const slot_part> slot_uses::get_parts() const {
        return p_parts;
    }

    slot_uses::part_range slot_uses::get_used_parts(const instruction &instruction) const {
        const auto place = find_place(instruction);

        if (!place || !p_is_removable[place->slot]) {
            return {};
        }

        const size_t first_index = p_first_parts[place->slot];
        const auto parts = std::span(p_parts).subspan(first_index, p_first_parts[place->slot + 1] - first_index);

        if (instruction.operation != opcode::clear_memory) {
            //the part starts at the same place, or is a SIMD value that starts before it
            const auto part = std::prev(std::ranges::upper_bound(parts, place->offset, {}, &slot_part::offset));

            return {.first = first_index + static_cast<size_t>(part - parts.begin()), .count = 1, .element = part->find_element(place->offset, instruction.type)};
        }

        const auto first = std::ranges::lower_bound(parts, place->offset, {}, &slot_part::offset);
        const auto end = std::ranges::lower_bound(first, parts.end(), place->offset + place->size, {}, &slot_part::offset);

        return {.first = first_index + static_cast<size_t>(first - parts.begin()), .count = static_cast<size_t>(end - first), .element = std::nullopt};
    }

    bool slot_uses::is_removed(const instruction &instruction) const {
        const auto place = find_place(instruction);

        return place && p_is_removable[place->slot];
    }
} // shade
