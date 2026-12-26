//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../c_call_operations.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <asmjit/a64.h>

#include "../c_struct_operations.hpp"
#include "../function_operations.hpp"
#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../shared_slot.hpp"
#include "../type_ids.hpp"
#include "../value_operations.hpp"
#include "c_call_layout.hpp"
#include "c_struct_passing.hpp"

namespace shade {
    namespace {
        constexpr uint32_t register_size = 8;
        /// The register for the address where C stores a struct that does not fit in the registers for a result.
        constexpr uint32_t result_address_register = 8;

        /// A value and the place where C expects it. `asmjit` does not know the rules for all of them.
        struct passed_value {
            machine_register value;
            asmjit::FuncValue place;
        };

        asmjit::FuncValue create_register_place(const machine_type type, const uint32_t number) {
            auto register_type = asmjit::RegType::kGp64;

            if (is_floating_point(type)) {
                register_type = type == machine_type::f32 ? asmjit::RegType::kVec32 : asmjit::RegType::kVec64;
            } else if (get_bit_count(type) <= 32) {
                register_type = asmjit::RegType::kGp32;
            }

            asmjit::FuncValue place{};
            place.init_reg(register_type, number, get_type_id(type));

            return place;
        }

        /// The size of a part of a struct. Only the last one can be smaller than its register.
        uint32_t get_part_size(const c_call_struct &structure, const machine_type type, const uint32_t offset) {
            return std::min(get_bit_count(type) / 8, structure.size - offset);
        }

        /// Reads the registers for a struct from its memory.
        void add_struct(machine_state &state, const c_call_struct &structure, const c_argument_place &place, const machine_register address, std::vector<passed_value> &passed) {
            const value_operations values(state);

            for (uint32_t index = 0; index < place.part_count; index++) {
                const uint32_t offset = index * get_bit_count(place.part_type) / 8;
                machine_register part{};

                if (is_floating_point(place.part_type)) {
                    part = values.create_register(place.part_type);
                    values.load(part, address, offset);
                } else {
                    part = c_struct_operations(state).load_part(address, offset, get_part_size(structure, place.part_type, offset));
                }

                passed.push_back({.value = part, .place = create_register_place(part.type, place.first_register + index)});
            }
        }
    }

    c_call_slot_sizes c_call_operations::get_slot_sizes(const c_call_signature &signature) {
        const auto layout = c_call_layout::create(signature);
        const auto result_passing = signature.result_structure ? c_struct_passing::create(*signature.result_structure) : c_struct_passing{};
        const bool has_parts = std::ranges::any_of(layout.places, [](const c_argument_place &place) { return place.is_in_struct && !place.stack_offset; });
        const bool has_result_parts = !result_passing.is_address && result_passing.part_count > 0;

        //each part is in a register before the next one is copied, and the result only exists after the call
        return {.arguments = layout.stack_size, .copies = has_parts || has_result_parts ? c_struct_operations::part_size : 0};
    }

    void c_call_operations::call_c(const machine_register address, const c_call_signature &signature, const std::vector<machine_register> &arguments, const std::optional<machine_register> result) const {
        check_argument_count(signature);

        const auto layout = c_call_layout::create(signature);
        const auto result_passing = signature.result_structure ? c_struct_passing::create(*signature.result_structure) : c_struct_passing{};
        const value_operations values(p_state);
        const c_struct_operations structs(p_state);
        std::vector<passed_value> passed;
        machine_register stack_values{};

        if (layout.stack_size > 0) {
            stack_values = values.create_register(machine_type::i64);
            values.slot_address(stack_values, function_operations(p_state).get_shared_slot(shared_slot::c_arguments, layout.stack_size, register_size));
        }

        for (size_t index = 0; index < arguments.size(); index++) {
            const auto &place = layout.places[index];
            const auto &parameter = signature.parameters[index];

            if (place.is_in_struct) {
                if (place.stack_offset) {
                    structs.copy(stack_values, *place.stack_offset, arguments[index], parameter.structure->size);
                } else {
                    add_struct(p_state, *parameter.structure, place, arguments[index], passed);
                }
            } else if (place.stack_offset) {
                values.store(stack_values, *place.stack_offset, arguments[index]);
            } else {
                const auto value = extend_small_integer(parameter, arguments[index]);
                passed.push_back({.value = value, .place = create_register_place(value.type, place.first_register)});
            }
        }

        //`asmjit` stores at least 4 bytes for an argument on the stack, which would change the one next to a smaller value
        for (uint32_t offset = 0; offset < layout.stack_size; offset += register_size) {
            const auto part = values.create_register(machine_type::i64);
            values.load(part, stack_values, offset);
            asmjit::FuncValue place{};
            place.init_stack(static_cast<int32_t>(offset), asmjit::TypeId::kInt64);
            passed.push_back({.value = part, .place = place});
        }

        if (result_passing.is_address) {
            passed.push_back({.value = result.value(), .place = create_register_place(machine_type::i64, result_address_register)});
        }

        asmjit::FuncSignature function(asmjit::CallConvId::kCDecl);

        if (signature.result) {
            function.set_ret(get_type_id(*signature.result));
        }

        for (const auto &[value, place] : passed) {
            function.add_arg(get_type_id(value.type));
        }

        asmjit::InvokeNode *node = nullptr;

        //the error is stored in the state
        if (p_state.compiler.invoke(asmjit::Out(node), processor_registers::get_integer(address), function) != asmjit::Error::kOk) {
            return;
        }

        auto &detail = node->detail();

        for (size_t index = 0; index < passed.size(); index++) {
            detail.arg(index) = passed[index].place;
            node->set_arg(index, processor_registers::get(passed[index].value));
        }

        detail._arg_stack_size = layout.stack_size;

        if (signature.result && result) {
            node->set_ret(0, processor_registers::get(*result));
        }

        if (!signature.result_structure || result_passing.is_address) {
            return;
        }

        std::vector<machine_register> parts;

        for (uint32_t index = 0; index < result_passing.part_count; index++) {
            const auto part = values.create_register(result_passing.part_type);
            detail.ret(index) = create_register_place(part.type, index);
            node->set_ret(index, processor_registers::get(part));
            parts.push_back(part);
        }

        for (uint32_t index = 0; index < result_passing.part_count; index++) {
            const uint32_t offset = index * get_bit_count(result_passing.part_type) / 8;

            if (is_floating_point(result_passing.part_type)) {
                values.store(result.value(), offset, parts[index]);
            } else {
                structs.store_part(result.value(), offset, parts[index], get_part_size(*signature.result_structure, result_passing.part_type, offset));
            }
        }
    }
} // shade
