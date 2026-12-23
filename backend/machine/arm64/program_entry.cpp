//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../program_entry.hpp"

#include <cstddef>
#include <cstdint>

#include "../machine_state.hpp"

namespace shade {
    namespace {
        using namespace asmjit::a64;

        //the registers x19 to x30 and d8 to d15, and the stack pointer of the previous `enter`
        constexpr int32_t frame_size = 176;
        constexpr int32_t float_offset = 96;
        constexpr int32_t previous_offset = 160;

        void save_registers(Compiler &compiler) {
            compiler.stp(x29, x30, ptr_pre(sp, -frame_size));
            compiler.mov(x29, sp);

            for (uint32_t index = 0; index < 5; index++) {
                compiler.stp(x(19 + index * 2), x(20 + index * 2), ptr(sp, static_cast<int32_t>(16 + index * 16)));
            }

            for (uint32_t index = 0; index < 4; index++) {
                compiler.stp(d(8 + index * 2), d(9 + index * 2), ptr(sp, static_cast<int32_t>(float_offset + index * 16)));
            }
        }

        void restore_registers(Compiler &compiler) {
            for (uint32_t index = 0; index < 5; index++) {
                compiler.ldp(x(19 + index * 2), x(20 + index * 2), ptr(sp, static_cast<int32_t>(16 + index * 16)));
            }

            for (uint32_t index = 0; index < 4; index++) {
                compiler.ldp(d(8 + index * 2), d(9 + index * 2), ptr(sp, static_cast<int32_t>(float_offset + index * 16)));
            }

            compiler.ldp(x29, x30, ptr_post(sp, frame_size));
        }
    }

    void program_entry::generate(machine_state &state) {
        auto &compiler = state.compiler;
        const auto state_address = reinterpret_cast<uint64_t>(&state.execution);
        const auto end = compiler.new_label();

        //enter(code, first, second, third): calls the code with the three values
        compiler.bind(state.enter);
        save_registers(compiler);
        compiler.mov(x16, state_address);
        compiler.ldr(x17, ptr(x16, offsetof(execution_state, stored_stack_pointer)));
        compiler.str(x17, ptr(sp, previous_offset));
        compiler.mov(x17, sp);
        compiler.str(x17, ptr(x16, offsetof(execution_state, stored_stack_pointer)));
        compiler.mov(x16, x0);
        compiler.mov(x0, x1);
        compiler.mov(x1, x2);
        compiler.mov(x2, x3);
        compiler.blr(x16);

        compiler.bind(end);
        compiler.mov(x16, state_address);
        compiler.ldr(x17, ptr(sp, previous_offset));
        compiler.str(x17, ptr(x16, offsetof(execution_state, stored_stack_pointer)));
        restore_registers(compiler);
        //`ret` of the compiler ends a function of `asmjit`, and this is not one
        compiler.emit(Inst::kIdRet, x30);

        //leave(reason, detail)
        compiler.bind(state.leave);
        compiler.mov(x16, state_address);
        compiler.str(x0, ptr(x16, offsetof(execution_state, reason)));
        compiler.str(x1, ptr(x16, offsetof(execution_state, detail)));
        compiler.ldr(x17, ptr(x16, offsetof(execution_state, stored_stack_pointer)));
        compiler.mov(sp, x17);
        compiler.b(end);
    }
} // shade
