//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_operations.hpp"

#include "machine_state.hpp"
#include "processor_registers.hpp"

namespace shade {
    value_operations::value_operations(machine_state &state) : p_state(state) {
    }

    machine_register value_operations::create_register(const machine_type type) const {
        return processor_registers::create(p_state, type);
    }

    void value_operations::code_address(const machine_register result, const machine_function &function) const {
        //the code of a large program can be too far away for an instruction, so the address comes from memory
        const auto &[label, address] = p_state.memory->function_addresses.emplace_back(asmjit::Label(function.entry.number), 0);

        constant(result, reinterpret_cast<uint64_t>(&address));
        load(result, result, 0);
    }
} // shade
