//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_operations.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include <shared/limits.hpp>

#include "../../../backend_exception.hpp"
#include "large_frame_operations.hpp"
#include "machine_state.hpp"
#include "processor_registers.hpp"
#include "simd_preparation.hpp"
#include "stack_check_operations.hpp"
#include "type_ids.hpp"
#include "value_operations.hpp"

namespace shade {
    static_assert(limits::maximum_machine_parameter_count <= asmjit::Globals::kMaxFuncArgs, "`asmjit` does not support this many parameters.");

    namespace {
        /// A node of `asmjit` that returns has room for two values.
        constexpr size_t maximum_result_count = 2;

        /// The types in the registers of the processor. A value that takes two registers is in the list twice.
        std::vector<machine_type> get_part_types(const std::vector<machine_type> &types) {
            std::vector<machine_type> parts;

            for (const auto type : types) {
                for (uint32_t part = 0; part < processor_registers::get_part_count(type); part++) {
                    parts.push_back(processor_registers::get_part({.type = type}, part).type);
                }
            }

            return parts;
        }

        asmjit::FuncSignature get_signature(const machine_state &state, const machine_signature &signature) {
            const auto parameters = get_part_types(signature.parameters);
            const auto results = get_part_types(signature.results);

            if (parameters.size() > limits::maximum_machine_parameter_count) {
                throw backend_exception("A function has too many parameters.");
            }

            if (results.size() > maximum_result_count) {
                throw backend_exception("A function has too many results.");
            }

            asmjit::FuncSignature result(asmjit::CallConvId::kCDecl);

            if (!results.empty()) {
                result.set_ret(get_type_id(results.front()));
            }

            for (const auto parameter : parameters) {
                result.add_arg(get_type_id(processor_registers::is_passed_by_address(state, parameter) ? machine_type::i64 : parameter));
            }

            return result;
        }

        /// A signature of `asmjit` has only one result, but its details have room for more.
        void add_second_result(const machine_signature &signature, asmjit::FuncDetail &detail) {
            const auto results = get_part_types(signature.results);

            if (results.size() == maximum_result_count) {
                detail.ret(1) = processor_registers::get_second_result(results[0], results[1]);
            }
        }

        /// `asmjit` puts a SIMD value directly after the previous argument on the stack, but C wants it at a multiple of 16. An instruction of ARM64 cannot always reach it otherwise.
        void align_stack_arguments(asmjit::FuncDetail &detail) {
            int32_t added_size = 0;

            for (uint32_t index = 0; index < detail.arg_count(); index++) {
                auto &argument = detail.arg(index);

                if (!argument.is_stack()) {
                    continue;
                }

                int32_t offset = argument.stack_offset() + added_size;

                if (asmjit::TypeUtils::is_vec(argument.type_id())) {
                    constexpr int32_t alignment = limits::maximum_alignment;
                    const int32_t aligned_offset = (offset + alignment - 1) / alignment * alignment;
                    added_size += aligned_offset - offset;
                    offset = aligned_offset;
                }

                argument.set_stack_offset(offset);
            }

            detail._arg_stack_size += static_cast<uint32_t>(added_size);
        }

        /// Stores the SIMD values that are passed by address, and returns the arguments with these addresses.
        std::vector<machine_register> replace_by_addresses(machine_state &state, const machine_signature &signature, const std::vector<machine_register> &arguments) {
            const value_operations values(state);
            auto passed = arguments;
            const uint32_t size = function_operations(state).get_simd_arguments_size(signature);

            if (size == 0) {
                return passed;
            }

            const auto slot = function_operations(state).get_shared_slot(shared_slot::simd_arguments, size, limits::maximum_alignment);
            uint32_t offset = 0;

            for (auto &argument : passed) {
                if (!processor_registers::is_passed_by_address(state, argument.type)) {
                    continue;
                }

                const auto address = values.create_register(machine_type::i64);
                values.store_slot(slot, offset, argument);
                values.slot_address(address, slot, offset);
                offset += get_bit_count(argument.type) / 8;
                argument = address;
            }

            return passed;
        }

        void invoke(machine_state &state, const auto &target, const machine_signature &signature, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) {
            const auto passed = replace_by_addresses(state, signature, arguments);
            asmjit::InvokeNode *node = nullptr;

            if (state.compiler.invoke(asmjit::Out(node), target, get_signature(state, signature)) != asmjit::Error::kOk) {
                return;
            }

            add_second_result(signature, node->detail());
            align_stack_arguments(node->detail());
            size_t argument_index = 0;
            size_t result_index = 0;

            for (const auto argument : passed) {
                for (uint32_t part = 0; part < processor_registers::get_part_count(argument.type); part++) {
                    node->set_arg(argument_index++, processor_registers::get(processor_registers::get_part(argument, part)));
                }
            }

            for (const auto result : results) {
                for (uint32_t part = 0; part < processor_registers::get_part_count(result.type); part++) {
                    node->set_ret(result_index++, processor_registers::get(processor_registers::get_part(result, part)));
                }
            }
        }
    }

    function_operations::function_operations(machine_state &state) : p_state(state) {
    }

    machine_function function_operations::create_function(const machine_signature &signature) const {
        return {.entry = {p_state.compiler.new_label().id()}, .signature = signature};
    }

    std::vector<machine_register> function_operations::begin_function(const machine_function &function, const std::optional<stack_check> &check, const std::optional<uint64_t> word_in_front) const {
        const auto signature = get_signature(p_state, function.signature);
        auto &compiler = p_state.compiler;

        if (word_in_front) {
            compiler.embed_uint64(*word_in_front);
        }

        compiler.bind(asmjit::Label(function.entry.number));

        asmjit::FuncNode *node = compiler.new_func(signature);
        std::vector<machine_register> parameters;

        //without memory for the node, `asmjit` has stored the error
        if (node == nullptr) {
            return parameters;
        }

        if (check) {
            stack_check_operations::generate(p_state, *check, {node->label().id()});
        }

        p_state.shared_slots = {};
        p_state.function_register_index = compiler.virt_regs().size();
        add_second_result(function.signature, node->detail());
        align_stack_arguments(node->detail());
        compiler.add_func(node);
        simd_preparation::prepare_function(p_state);
        size_t argument_index = 0;

        for (const auto type : function.signature.parameters) {
            const auto parameter = processor_registers::create(p_state, type);
            parameters.push_back(parameter);

            if (processor_registers::is_passed_by_address(p_state, type)) {
                const auto address = processor_registers::create(p_state, machine_type::i64);
                node->set_arg(argument_index++, processor_registers::get(address));
                value_operations(p_state).load(parameter, address, 0);
                continue;
            }

            for (uint32_t part = 0; part < processor_registers::get_part_count(type); part++) {
                node->set_arg(argument_index++, processor_registers::get(processor_registers::get_part(parameter, part)));
            }
        }

        return parameters;
    }

    void function_operations::end_function() const {
        large_frame_operations::prepare_function(p_state);
        p_state.compiler.end_func();
    }

    machine_slot function_operations::create_slot(const uint32_t size, const uint32_t alignment) const {
        asmjit::BaseMem memory;
        p_state.compiler._new_stack(asmjit::Out(memory), size, alignment);

        return {memory.base_id()};
    }

    machine_slot function_operations::get_shared_slot(const shared_slot use, const uint32_t size, const uint32_t alignment) const {
        auto &slot = p_state.shared_slots[static_cast<size_t>(use)];

        if (!slot) {
            slot = create_slot(size, alignment);
            return *slot;
        }

        auto &compiler = p_state.compiler;

        //without memory for the slot, `asmjit` has stored the error
        if (compiler.is_virt_id_valid(slot->number)) {
            const auto *const memory = compiler.virt_reg_by_id(slot->number);
            compiler.set_stack_size(slot->number, std::max(memory->virt_size(), size), std::max(memory->alignment(), alignment));
        }

        return *slot;
    }

    uint32_t function_operations::get_simd_arguments_size(const machine_signature &signature) const {
        uint32_t size = 0;

        for (const auto parameter : signature.parameters) {
            if (processor_registers::is_passed_by_address(p_state, parameter)) {
                size += get_bit_count(parameter) / 8;
            }
        }

        return size;
    }

    void function_operations::call(const machine_function &function, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const {
        invoke(p_state, asmjit::Label(function.entry.number), function.signature, arguments, results);
    }

    void function_operations::call_address(const machine_register address, const machine_signature &signature, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const {
        invoke(p_state, processor_registers::get_integer(address), signature, arguments, results);
    }

    void function_operations::store_return_address() const {
        const value_operations values(p_state);
        const auto returned_to = values.create_register(machine_type::i64);
        const auto place = values.create_register(machine_type::i64);
        return_address(returned_to);
        values.constant(place, reinterpret_cast<uint64_t>(&p_state.execution.call_address));
        values.store(place, 0, returned_to);
    }

    void function_operations::return_values(const std::vector<machine_register> &values) const {
        std::array<asmjit::Operand, maximum_result_count> operands;
        size_t operand_index = 0;

        for (size_t index = 0; index < values.size(); index++) {
            auto value = values[index];

            //`asmjit` cannot move one register to two places
            if (index > 0 && value == values[0]) {
                value = processor_registers::create(p_state, value.type);
                value_operations(p_state).copy(value, values[0]);
            }

            for (uint32_t part = 0; part < processor_registers::get_part_count(value.type); part++) {
                operands.at(operand_index++) = processor_registers::get(processor_registers::get_part(value, part));
            }
        }

        p_state.compiler.add_ret(operands[0], operands[1]);
    }

    void function_operations::leave(const machine_register reason, const machine_register detail) const {
        invoke(p_state, p_state.leave, {.parameters = {machine_type::i64, machine_type::i64}}, {reason, detail}, {});
        //the call never returns, but `asmjit` does not know that and needs an end of the path
        return_values({});
    }
} // shade
