//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "../function_operations.hpp"

#include <cstdint>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
    void function_operations::return_address(const machine_register result) const {
        auto *const function = p_state.compiler.func();

        //without memory for the function, `asmjit` has stored the error
        if (function == nullptr) {
            return;
        }

        function->frame().set_preserved_fp();
        //the frame pointer has the address of its own old value, which takes 8 bytes
        p_state.compiler.mov(processor_registers::get_integer(result), asmjit::x86::qword_ptr(asmjit::x86::rbp, sizeof(uint64_t)));
    }
} // shade
