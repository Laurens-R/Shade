//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "copied_parts.hpp"

#include <algorithm>
#include <ranges>

#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

namespace shade {
    copied_parts::copied_parts(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_places(function, definitions), p_is_divisible(p_places.find_separate_slots(true)), p_copies_of_slots(function.slots.size()) {
        find_uses();

        if (p_copies.empty()) {
            return;
        }

        //at least one slot less is divisible after each round that does not succeed
        while (!find_parts()) {
        }

        find_divided_copies();
    }

    bool copied_parts::is_divided(const std::optional<slot_range> &place) const {
        return place && p_is_divisible[place->slot];
    }

    void copied_parts::keep_slot(const size_t slot) {
        p_is_divisible[slot] = false;
        p_has_changed = true;
    }

    void copied_parts::add_copy(const size_t block, const size_t index) {
        const auto operands = p_function.get_operands(p_function.blocks[block].instructions[index]);
        const auto size = p_places.find_constant(operands[2]);

        if (!size) {
            return;
        }

        slot_copy copy = {.block = block, .instruction = index, .target = p_places.find(operands[0], 0, *size), .source = p_places.find(operands[1], 0, *size)};

        for (auto *const place : {&copy.target, &copy.source}) {
            if (*place && !p_places.is_inside_slot(**place)) {
                keep_slot((*place)->slot);
            }

            if (!is_divided(*place)) {
                place->reset();
            }
        }

        if (copy.target && copy.source && copy.target->slot == copy.source->slot) {
            keep_slot(copy.target->slot);
            return;
        }

        if (!copy.target && !copy.source) {
            return;
        }

        for (const auto &place : {copy.target, copy.source}) {
            if (place) {
                p_copies_of_slots[place->slot].push_back(p_copies.size());
            }
        }

        p_copies.push_back(copy);
    }

    void copied_parts::add_use(const instruction &instruction) {
        const bool is_cleared = instruction.operation == opcode::clear_memory;

        if (!is_cleared && instruction.operation != opcode::load && instruction.operation != opcode::store) {
            return;
        }

        const auto operands = p_function.get_operands(instruction);
        const auto size = is_cleared ? p_places.find_constant(operands[1]) : std::optional<uint64_t>(get_size(instruction.type));
        const auto place = size ? p_places.find(operands[0], is_cleared ? 0 : instruction.fixed_value, *size) : std::nullopt;

        if (!is_divided(place)) {
            return;
        }

        if (!p_places.is_inside_slot(*place)) {
            keep_slot(place->slot);
        } else if (is_cleared) {
            p_cleared_places.push_back(*place);
        } else {
            p_used_parts.push_back({.slot = place->slot, .offset = place->offset, .type = instruction.type});
        }
    }

    void copied_parts::find_uses() {
        for (size_t block = 0; block < p_function.blocks.size(); ++block) {
            const auto &instructions = p_function.blocks[block].instructions;

            for (size_t index = 0; index < instructions.size(); ++index) {
                if (instructions[index].operation == opcode::copy_memory) {
                    add_copy(block, index);
                } else {
                    add_use(instructions[index]);
                }
            }
        }
    }

    void copied_parts::keep_slots_that_are_only_copied() {
        std::vector<bool> is_used(p_slots.size(), false);
        std::vector<size_t> open_slots;

        const auto add_slot = [this, &is_used, &open_slots](const size_t slot) {
            if (p_is_divisible[slot] && !is_used[slot]) {
                is_used[slot] = true;
                open_slots.push_back(slot);
            }
        };

        for (const auto &part : p_used_parts) {
            add_slot(part.slot);
        }

        while (!open_slots.empty()) {
            const size_t slot = open_slots.back();
            open_slots.pop_back();

            for (const size_t index : p_copies_of_slots[slot]) {
                for (const auto &place : {p_copies[index].target, p_copies[index].source}) {
                    if (place) {
                        add_slot(place->slot);
                    }
                }
            }
        }

        for (size_t slot = 0; slot < p_slots.size(); ++slot) {
            //one without copies has nothing to divide
            if (p_is_divisible[slot] && !is_used[slot] && !p_copies_of_slots[slot].empty()) {
                keep_slot(slot);
            }
        }
    }

    void copied_parts::add_part(const added_part &part) {
        std::vector open_parts = {part};

        while (!open_parts.empty()) {
            const auto [slot, offset, type] = open_parts.back();
            open_parts.pop_back();

            if (!p_is_divisible[slot]) {
                continue;
            }

            const auto addition = p_slots[slot].add(offset, type);

            if (addition == divided_slot::addition::impossible) {
                keep_slot(slot);
            }

            if (addition != divided_slot::addition::added) {
                continue;
            }

            for (const size_t index : p_copies_of_slots[slot]) {
                const auto &[block, instruction, target, source] = p_copies[index];

                if (!target || !source) {
                    continue;
                }

                const bool is_target = target->slot == slot;
                const auto &from = is_target ? *target : *source;
                const auto &to = is_target ? *source : *target;

                if (offset >= from.offset && offset + get_size(type) <= from.offset + from.size) {
                    open_parts.push_back({.slot = to.slot, .offset = offset - from.offset + to.offset, .type = type});
                }
            }
        }
    }

    void copied_parts::add_missing_parts() {
        std::vector<slot_range> places;

        for (const auto &copy : p_copies) {
            for (const auto &place : {copy.target, copy.source}) {
                if (is_divided(place)) {
                    places.push_back(*place);
                }
            }
        }

        //a part of a small copy is never too large for the ones that contain it
        std::ranges::stable_sort(places, {}, &slot_range::size);

        for (const auto &place : places) {
            while (p_is_divisible[place.slot]) {
                const auto missing = p_slots[place.slot].find_missing_part(place.offset, place.offset + place.size);

                if (!missing) {
                    break;
                }

                add_part({.slot = place.slot, .offset = missing->distance, .type = missing->type});
            }
        }
    }

    void copied_parts::keep_slots_with_divided_parts() {
        const auto check_place = [this](const std::optional<slot_range> &place) {
            if (is_divided(place) && (p_slots[place->slot].is_inside_part(place->offset) || p_slots[place->slot].is_inside_part(place->offset + place->size))) {
                keep_slot(place->slot);
            }
        };

        for (const auto &copy : p_copies) {
            check_place(copy.target);
            check_place(copy.source);
        }

        for (const auto &place : p_cleared_places) {
            check_place(place);
        }
    }

    void copied_parts::keep_slots_with_many_parts() {
        for (const auto &copy : p_copies) {
            for (const auto &place : {copy.target, copy.source}) {
                if (is_divided(place) && p_slots[place->slot].get_parts(place->offset, place->offset + place->size).size() > limits::maximum_copied_parts) {
                    keep_slot(place->slot);
                }
            }
        }
    }

    bool copied_parts::find_parts() {
        p_has_changed = false;
        p_slots.assign(p_function.slots.size(), {});
        keep_slots_that_are_only_copied();

        for (const auto &part : p_used_parts) {
            add_part(part);
        }

        keep_slots_with_divided_parts();

        if (p_has_changed) {
            return false;
        }

        add_missing_parts();
        keep_slots_with_divided_parts();
        keep_slots_with_many_parts();

        return !p_has_changed;
    }

    void copied_parts::find_divided_copies() {
        for (const auto &copy : p_copies) {
            const auto &place = is_divided(copy.target) ? copy.target : copy.source;

            if (is_divided(place)) {
                p_divided_copies.push_back({.block = copy.block, .instruction = copy.instruction, .parts = p_slots[place->slot].get_parts(place->offset, place->offset + place->size)});
            }
        }
    }

    std::span<const divided_copy> copied_parts::get_copies() const {
        return p_divided_copies;
    }
} // shade
