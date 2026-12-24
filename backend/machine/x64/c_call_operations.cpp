//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../c_call_operations.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <asmjit/x86.h>

#include "../c_struct_operations.hpp"
#include "../function_operations.hpp"
#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../shared_slot.hpp"
#include "../type_ids.hpp"
#include "../value_operations.hpp"
#include "c_struct_passing.hpp"

namespace shade {
    namespace {
        /// Windows needs the copy of a struct at a multiple of this.
        constexpr uint32_t struct_copy_alignment = 16;

        /// How much the copy of a struct takes in the slot. 0 if no copy is needed.
        uint32_t get_copy_size(const c_call_parameter &parameter) {
            if (!parameter.structure || get_struct_passing(*parameter.structure) != c_struct_passing::address || parameter.structure->alignment >= struct_copy_alignment) {
                return 0;
            }

            return (parameter.structure->size + struct_copy_alignment - 1) / struct_copy_alignment * struct_copy_alignment;
        }

        /// The size of all copies of a call together, because C uses them at the same time. The address of the function comes after them.
        uint32_t get_copies_size(const c_call_signature &signature) {
            uint32_t size = 0;

            for (const auto &parameter : signature.parameters) {
                size += get_copy_size(parameter);
            }

            return size;
        }

        /// The slot must be large enough for all copies of the call.
        machine_register copy_struct(machine_state &state, const machine_register address, const c_call_struct &structure, const machine_slot slot, const uint32_t offset) {
            const value_operations values(state);
            const auto copy = values.create_register(machine_type::i64);
            values.slot_address(copy, slot, offset);
            c_struct_operations(state).copy(copy, 0, address, structure.size);

            return copy;
        }

        /// A place in the slot with the address of the function.
        asmjit::x86::Mem store_function_address(machine_state &state, const machine_register address, const machine_slot slot, const uint32_t offset) {
            auto memory = asmjit::x86::qword_ptr(asmjit::x86::gpq(slot.number), static_cast<int32_t>(offset));
            memory.set_reg_home();
            state.compiler.mov(memory, processor_registers::get_integer(address));

            return memory;
        }
    }

    c_call_slot_sizes c_call_operations::get_slot_sizes(const c_call_signature &signature) {
        //`asmjit` stores the arguments on the stack itself
        c_call_slot_sizes sizes{.arguments = 0, .copies = get_copies_size(signature)};

        if (signature.first_variable_argument) {
            sizes.copies += sizeof(uint64_t);
        }

        //the result only exists after the call, when the copies are not needed anymore
        if (signature.result_structure && get_struct_passing(*signature.result_structure) == c_struct_passing::integer) {
            sizes.copies = std::max(sizes.copies, c_struct_operations::part_size);
        }

        return sizes;
    }

    void c_call_operations::call_c(const machine_register address, const c_call_signature &signature, const std::vector<machine_register> &arguments, const std::optional<machine_register> result) const {
        check_argument_count(signature);

        const auto result_passing = signature.result_structure ? get_struct_passing(*signature.result_structure) : c_struct_passing::not_passed;
        const c_struct_operations structs(p_state);
        std::vector<machine_register> passed;
        std::optional<size_t> first_variable_argument;
        std::optional<machine_register> returned = result;
        const uint32_t slot_size = get_slot_sizes(signature).copies;
        machine_slot slot{};
        uint32_t copy_offset = 0;

        if (slot_size > 0) {
            slot = function_operations(p_state).get_shared_slot(shared_slot::c_copies, slot_size, struct_copy_alignment);
        }

        if (result_passing == c_struct_passing::address) {
            passed.push_back(result.value());
        }

        for (size_t index = 0; index < arguments.size(); index++) {
            const auto &parameter = signature.parameters[index];

            //an empty struct and the address for the result change the index
            if (signature.first_variable_argument == index) {
                first_variable_argument = passed.size();
            }

            if (!parameter.structure) {
                passed.push_back(extend_small_integer(parameter, arguments[index]));
                continue;
            }

            switch (get_struct_passing(*parameter.structure)) {
                case c_struct_passing::not_passed:
                    break;
                case c_struct_passing::integer:
                    passed.push_back(structs.load_part(arguments[index], 0, parameter.structure->size));
                    break;
                case c_struct_passing::address: {
                    const uint32_t copy_size = get_copy_size(parameter);
                    passed.push_back(copy_size == 0 ? arguments[index] : copy_struct(p_state, arguments[index], *parameter.structure, slot, copy_offset));
                    copy_offset += copy_size;
                    break;
                }
            }
        }

        asmjit::FuncSignature function(asmjit::CallConvId::kCDecl);

        if (signature.result) {
            function.set_ret(get_type_id(*signature.result));
        } else if (result_passing == c_struct_passing::integer) {
            returned = value_operations(p_state).create_register(machine_type::i64);
            function.set_ret(asmjit::TypeId::kInt64);
        }

        for (const auto value : passed) {
            function.add_arg(get_type_id(value.type));
        }

        //with this, `asmjit` also passes a floating-point number in an integer register
        if (signature.first_variable_argument) {
            function.set_va_index(static_cast<uint32_t>(first_variable_argument.value_or(passed.size())));
        }

        asmjit::InvokeNode *node = nullptr;

        //for variable arguments, `asmjit` writes to integer registers just before the call, and one of them could have the address
        const auto error = signature.first_variable_argument
                               ? p_state.compiler.invoke(asmjit::Out(node), store_function_address(p_state, address, slot, copy_offset), function)
                               : p_state.compiler.invoke(asmjit::Out(node), processor_registers::get_integer(address), function);

        //the error is stored in the state
        if (error != asmjit::Error::kOk) {
            return;
        }

        for (size_t index = 0; index < passed.size(); index++) {
            node->set_arg(index, processor_registers::get(passed[index]));
        }

        if (function.has_ret() && returned) {
            node->set_ret(0, processor_registers::get(*returned));
        }

        if (result_passing == c_struct_passing::integer) {
            structs.store_part(result.value(), 0, *returned, signature.result_structure->size);
        }
    }
} // shade
