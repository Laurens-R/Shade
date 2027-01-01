//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "machine_code.hpp"

#include <utility>

#include "machine_state.hpp"
#include "program_entry.hpp"

namespace shade {
    machine_code::machine_code(execution_state &execution, const bool uses_simd) : p_state(std::make_unique<machine_state>(execution, uses_simd)), values(*p_state), integers(*p_state), floats(*p_state), comparisons(*p_state), conversions(*p_state), simd(*p_state), control(*p_state), functions(*p_state), c_calls(*p_state) {
        program_entry::generate(*p_state);
    }

    machine_code::~machine_code() = default;

    executable_code machine_code::finish() {
        p_state->compiler.finalize();
        p_state->throw_error();

        void *base = nullptr;

        if (const auto error = p_state->memory->runtime.add(&base, &p_state->holder); error != asmjit::Error::kOk) {
            p_state->handle_error(error, asmjit::stringify_error(error), nullptr);
            p_state->throw_error();
        }

        p_state->base_address = reinterpret_cast<uint64_t>(base);

        for (auto &[label, address] : p_state->memory->function_addresses) {
            address = get_address(machine_label{label.id()});
        }

        return executable_code(std::move(p_state->memory), get_address(machine_label{p_state->enter.id()}));
    }

    uint64_t machine_code::get_address(const machine_label label) const {
        return p_state->base_address + p_state->holder.label_offset_from_base(label.number);
    }

    uint64_t machine_code::get_address(const machine_function &function) const {
        return get_address(function.entry);
    }
} // shade
