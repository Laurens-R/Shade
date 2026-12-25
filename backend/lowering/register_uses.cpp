//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "register_uses.hpp"

#include <cstddef>

#include <shared/bytecode/block_targets.hpp>

namespace shade {
    void register_uses::add_block(const register_number value, const block_number block) {
        auto &use = p_uses[get_index(value)];

        if (use.is_used && use.block != block) {
            use.is_in_one_block = false;
        }

        use.block = block;
        use.is_used = true;
    }

    void register_uses::add_use(const register_number value, const block_number block) {
        add_block(value, block);
        ++p_uses[get_index(value)].count;
    }

    register_uses::register_uses(const bytecode_function &function, const reachable_blocks &blocks, const known_values &known) : p_uses(function.register_types.size()) {
        for (size_t index = 0; index < function.blocks.size(); ++index) {
            const auto block = create_number<block_number>(index);

            if (!blocks.contains(block)) {
                continue;
            }

            for (const auto parameter : function.blocks[index].parameters) {
                //every jump to the block gives it a value
                p_uses[get_index(parameter)].is_in_one_block = false;
            }

            for (const auto &instruction : function.blocks[index].instructions) {
                for (size_t result = 0; result < instruction.result_count; ++result) {
                    const auto value = create_number<register_number>(get_index(instruction.result) + result);
                    add_block(value, block);

                    if (const auto *const place = std::get_if<register_place>(&known.get(value))) {
                        //the address is needed wherever this value is used
                        p_uses[get_index(place->address)].is_in_one_block = false;
                    }
                }

                for (const auto operand : function.get_operands(instruction)) {
                    add_use(operand, block);
                }

                for (const auto &target : get_targets(function, instruction)) {
                    for (const auto argument : function.get_arguments(target)) {
                        add_use(argument, block);
                    }
                }
            }
        }
    }

    bool register_uses::is_in_one_block(const register_number value) const {
        return p_uses[get_index(value)].is_in_one_block;
    }

    uint32_t register_uses::get_count(const register_number value) const {
        return p_uses[get_index(value)].count;
    }

    bool register_uses::remove_use(const register_number value) {
        return --p_uses[get_index(value)].count == 0;
    }
} // shade
