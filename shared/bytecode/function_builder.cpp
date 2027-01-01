//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_builder.hpp"

#include <utility>

#include "opcode_table.hpp"

namespace shade {
    namespace {
        /// The lists that grow with the code of the function.
        void for_each_list(bytecode_function &function, const auto &use_list) {
            use_list(function.slots);
            use_list(function.blocks);
            use_list(function.register_types);
            use_list(function.operands);
            use_list(function.targets);
            use_list(function.positions);
        }
    }

    function_builder::function_builder(bytecode_program &program, const function_number function, list_storage *const lists)
        : p_writer(program, function), p_lists(lists), constants(p_writer), memory(p_writer), integers(p_writer), floats(p_writer), comparisons(p_writer), conversions(p_writer), simd(p_writer), checks(p_writer), calls(p_writer), block_ends(p_writer) {
        if (p_lists != nullptr) {
            for_each_list(p_writer.get_function(), [this](auto &list) {
                p_lists->take(list);
            });
        }

        set_block(add_block(p_writer.get_function().signature.get_argument_types()));
    }

    function_number function_builder::add_function(bytecode_program &program, const std::string &name, const function_signature &signature) {
        const auto number = create_number<function_number>(program.functions.size());
        program.functions.push_back({.name = name, .signature = signature});

        return number;
    }

    signature_number function_builder::add_signature(const function_signature &signature) {
        return p_writer.add_signature(signature);
    }

    block_number function_builder::add_block(const std::vector<bytecode_type> &parameter_types) {
        bytecode_block block;

        if (p_lists != nullptr) {
            p_lists->take(block.instructions);
        }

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

        return !instructions.empty() && ends_block(instructions.back().operation);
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

    void function_builder::finish() {
        if (p_lists == nullptr) {
            return;
        }

        auto &function = p_writer.get_function();

        for (auto &block : function.blocks) {
            p_lists->finish(block.instructions);
        }

        for_each_list(function, [this](auto &list) {
            p_lists->finish(list);
        });
    }
} // shade
