//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../stack_check_operations.hpp"

#include <cstddef>
#include <cstdint>

#include "../machine_state.hpp"

namespace shade {
    void stack_check_operations::generate(machine_state &state, const stack_check &check, const machine_label body) {
        using namespace asmjit::a64;

        auto &compiler = state.compiler;

        //x16 and x17 never contain a parameter, and a function does not have to keep them
        if (!check.always_fails) {
            compiler.mov(x17, check.size);
            compiler.sub(x17, sp, x17);
            compiler.mov(x16, reinterpret_cast<uint64_t>(&state.execution));
            compiler.ldr(x16, ptr(x16, offsetof(execution_state, stack_limit)));
            compiler.cmp(x17, x16);
            compiler.b_hs(asmjit::Label(body.number));
        }

        compiler.mov(x0, check.reason);
        compiler.mov(x1, x30);
        compiler.b(state.leave);
    }
} // shade
