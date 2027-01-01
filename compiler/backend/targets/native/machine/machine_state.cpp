//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "machine_state.hpp"

#include <new>

#include "../../../backend_exception.hpp"
#include "large_frame_operations.hpp"
#include "simd_preparation.hpp"

namespace shade {
    machine_state::machine_state(execution_state &execution, const bool uses_simd) : execution(execution), uses_simd(uses_simd) {
        holder.init(memory->runtime.environment(), memory->runtime.cpu_features());
        holder.set_error_handler(this);
        holder.attach(&compiler);
        large_frame_operations::prepare_compiler(*this);
        simd_preparation::prepare_compiler(*this);
        enter = compiler.new_label();
        leave = compiler.new_label();
    }

    void machine_state::handle_error(const asmjit::Error error, const char *message, asmjit::BaseEmitter *) {
        if (first_error == asmjit::Error::kOk) {
            first_error = error;
            first_error_message = message;
        }
    }

    void machine_state::throw_error() const {
        if (first_error == asmjit::Error::kOutOfMemory) {
            throw std::bad_alloc();
        }

        if (first_error != asmjit::Error::kOk) {
            throw backend_exception("The machine code cannot be generated: " + first_error_message);
        }
    }
} // shade
