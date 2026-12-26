//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_operations.hpp"

#include <algorithm>
#include <cstddef>

#include <shared/limits.hpp>

#include "../../../backend_exception.hpp"
#include "large_frame_operations.hpp"
#include "machine_state.hpp"
#include "processor_registers.hpp"
#include "stack_check_operations.hpp"
#include "type_ids.hpp"
#include "value_operations.hpp"

namespace shade {
    static_assert(limits::maximum_machine_parameter_count <= asmjit::Globals::kMaxFuncArgs, "`asmjit` does not support this many parameters.");

    namespace {
        asmjit::FuncSignature get_signature(const machine_signature &signature) {
            if (signature.parameters.size() > limits::maximum_machine_parameter_count) {
                throw backend_exception("A function has too many parameters.");
            }

            asmjit::FuncSignature result(asmjit::CallConvId::kCDecl);

            if (!signature.results.empty()) {
                result.set_ret(get_type_id(signature.results.front()));
            }

            for (const auto parameter : signature.parameters) {
                result.add_arg(get_type_id(parameter));
            }

            return result;
        }

        /// A signature of `asmjit` has only one result, but its details have room for more.
        void add_second_result(const machine_signature &signature, asmjit::FuncDetail &detail) {
            if (signature.results.size() == 2) {
                detail.ret(1) = processor_registers::get_second_result(signature.results[0], signature.results[1]);
            }
        }

        void invoke(machine_state &state, const auto &target, const machine_signature &signature, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) {
            asmjit::InvokeNode *node = nullptr;

            if (state.compiler.invoke(asmjit::Out(node), target, get_signature(signature)) != asmjit::Error::kOk) {
                return;
            }

            add_second_result(signature, node->detail());

            for (size_t index = 0; index < arguments.size(); index++) {
                node->set_arg(index, processor_registers::get(arguments[index]));
            }

            for (size_t index = 0; index < results.size(); index++) {
                node->set_ret(index, processor_registers::get(results[index]));
            }
        }
    }

    function_operations::function_operations(machine_state &state) : p_state(state) {
    }

    machine_function function_operations::create_function(const machine_signature &signature) const {
        return {.entry = {p_state.compiler.new_label().id()}, .signature = signature};
    }

    std::vector<machine_register> function_operations::begin_function(const machine_function &function, const std::optional<stack_check> &check, const std::optional<uint64_t> word_in_front) const {
        const auto signature = get_signature(function.signature);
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
        compiler.add_func(node);

        for (size_t index = 0; index < function.signature.parameters.size(); index++) {
            const auto type = function.signature.parameters[index];
            const auto parameter = processor_registers::create(p_state, type);

            node->set_arg(index, processor_registers::get(parameter));
            parameters.push_back(parameter);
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

    void function_operations::call(const machine_function &function, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const {
        invoke(p_state, asmjit::Label(function.entry.number), function.signature, arguments, results);
    }

    void function_operations::call_address(const machine_register address, const machine_signature &signature, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const {
        invoke(p_state, processor_registers::get_integer(address), signature, arguments, results);
    }

    void function_operations::return_values(const std::vector<machine_register> &values) const {
        asmjit::Operand first;
        asmjit::Operand second;

        if (!values.empty()) {
            first = processor_registers::get(values[0]);
        }

        if (values.size() == 2) {
            auto second_value = values[1];

            //`asmjit` cannot move one register to two places
            if (second_value == values[0]) {
                second_value = processor_registers::create(p_state, second_value.type);
                value_operations(p_state).copy(second_value, values[0]);
            }

            second = processor_registers::get(second_value);
        }

        p_state.compiler.add_ret(first, second);
    }

    void function_operations::leave(const machine_register reason, const machine_register detail) const {
        invoke(p_state, p_state.leave, {.parameters = {machine_type::i64, machine_type::i64}}, {reason, detail}, {});
        //the call never returns, but `asmjit` does not know that and needs an end of the path
        return_values({});
    }
} // shade
