//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "../function_operations.hpp"

#include <cstdint>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "stack_parameter_pass.hpp"

namespace shade {
    void function_operations::return_address(const machine_register result) const {
        auto &compiler = p_state.compiler;
        auto *const function = compiler.func();

        //without memory for the function, `asmjit` has stored the error
        if (function == nullptr) {
            return;
        }

        function->frame().set_preserved_fp();

        //`asmjit` does not store this error itself
        if (const auto error = stack_parameter_pass::prepare_compiler(compiler); error != asmjit::Error::kOk) {
            p_state.handle_error(error, asmjit::stringify_error(error), &compiler);
        }

        const auto address = processor_registers::get_integer(result);
        //the pass changes every memory operand with the frame pointer itself
        compiler.mov(address, asmjit::a64::x29);
        //the frame pointer has the address of its own old value, which takes 8 bytes
        compiler.ldr(address, asmjit::a64::ptr(address, sizeof(uint64_t)));
    }
} // shade
