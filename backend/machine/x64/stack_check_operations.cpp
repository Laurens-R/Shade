//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../stack_check_operations.hpp"

#include <cstddef>
#include <cstdint>

#include "../machine_state.hpp"

namespace shade {
    void stack_check_operations::generate(machine_state &state, const stack_check &check, const machine_label body) {
        using namespace asmjit::x86;

        auto &compiler = state.compiler;
        asmjit::CallConv convention;
        convention.init(asmjit::CallConvId::kCDecl, state.holder.environment());

        const uint8_t *parameters = convention.passed_order(asmjit::RegGroup::kGp);

        //r10 and r11 never contain a parameter, and a function does not have to keep them
        if (!check.always_fails) {
            compiler.lea(r11, ptr(rsp, -static_cast<int32_t>(check.size)));
            compiler.mov(r10, reinterpret_cast<uint64_t>(&state.execution));
            compiler.cmp(r11, ptr(r10, offsetof(execution_state, stack_limit)));
            compiler.jae(asmjit::Label(body.number));
        }

        compiler.mov(gpq(parameters[0]), check.reason);
        compiler.mov(gpq(parameters[1]), ptr(rsp));
        compiler.jmp(state.leave);
    }
} // shade
