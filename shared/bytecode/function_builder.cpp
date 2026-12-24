//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_builder.hpp"

#include <utility>

#include "opcode_table.hpp"

namespace shade {
    function_builder::function_builder(bytecode_program &program, const function_number function)
        : p_writer(program, function), constants(p_writer), memory(p_writer), integers(p_writer), floats(p_writer), comparisons(p_writer), conversions(p_writer), checks(p_writer), calls(p_writer), block_ends(p_writer) {
        set_block(add_block(p_writer.get_function().signature.parameters));
    }

    function_number function_builder::add_function(bytecode_program &program, const std::string &name, const function_signature &signature) {
        const auto number = create_number<function_number>(program.functions.size());
        program.functions.push_back({.name = name, .signature = signature});

        return number;
    }

    block_number function_builder::add_block(const std::vector<bytecode_type> &parameter_types) {
        bytecode_block block;

        for (const auto type : parameter_types) {
            block.parameters.push_back(p_writer.add_register(type));
        }

        auto &blocks = p_writer.get_function().blocks;
        blocks.push_back(std::move(block));

        return create_number<block_number>(blocks.size() - 1);
    }

    register_number function_builder::get_parameter(const block_number block, const size_t index) const {
        return p_writer.get_function().blocks[get_index(block)].parameters[index];
    }

    block_number function_builder::get_block() const {
        return p_writer.get_block();
    }

    void function_builder::set_block(const block_number block) {
        p_writer.set_block(block);
    }

    bool function_builder::is_block_ended() const {
        const auto &instructions = p_writer.get_function().blocks[get_index(get_block())].instructions;

        return !instructions.empty() && get_properties(instructions.back().operation).ends_block;
    }

    code_place function_builder::get_place() const {
        const size_t instruction_count = p_writer.get_function().blocks[get_index(get_block())].instructions.size();

        return {.block = get_block(), .instruction_index = p_writer.get_instruction_index().value_or(instruction_count)};
    }

    void function_builder::insert_at(const code_place &place, const std::function<void()> &emit_code) {
        const auto current_block = get_block();
        const auto current_index = p_writer.get_instruction_index();
        set_block(place.block);
        p_writer.set_instruction_index(place.instruction_index);
        emit_code();
        set_block(current_block);
        p_writer.set_instruction_index(current_index);
    }

    slot_number function_builder::add_slot(const size_t size, const size_t alignment) {
        auto &slots = p_writer.get_function().slots;
        slots.push_back({.size = size, .alignment = alignment});

        return create_number<slot_number>(slots.size() - 1);
    }

    void function_builder::set_position(const bytecode_position &position) {
        p_writer.set_position(position);
    }

    bytecode_type function_builder::get_type(const register_number value) const {
        return p_writer.get_type(value);
    }
} // shade
