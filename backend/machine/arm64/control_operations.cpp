//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../control_operations.hpp"

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"

namespace shade {
    namespace {
        /// Compares an `i8` or `i16` with 0, without the bits that its type does not have.
        void test_small_integer(machine_state &state, const machine_register value) {
            state.compiler.tst(processor_registers::get_integer(value), value.type == machine_type::i8 ? 0xFF : 0xFFFF);
        }
    }

    control_operations::control_operations(machine_state &state) : p_state(state) {
    }

    machine_label control_operations::create_label() const {
        return {p_state.compiler.new_label().id()};
    }

    void control_operations::place_label(const machine_label label) const {
        p_state.compiler.bind(asmjit::Label(label.number));
    }

    void control_operations::jump(const machine_label target) const {
        p_state.compiler.b(asmjit::Label(target.number));
    }

    void control_operations::jump_if_true(const machine_register condition, const machine_label target) const {
        const asmjit::Label label(target.number);

        //one instruction is enough if all bits of the register are defined
        if (get_bit_count(condition.type) >= 32) {
            p_state.compiler.cbnz(processor_registers::get_integer(condition), label);
            return;
        }

        test_small_integer(p_state, condition);
        p_state.compiler.b_ne(label);
    }

    void control_operations::jump_if_false(const machine_register condition, const machine_label target) const {
        const asmjit::Label label(target.number);

        if (get_bit_count(condition.type) >= 32) {
            p_state.compiler.cbz(processor_registers::get_integer(condition), label);
            return;
        }

        test_small_integer(p_state, condition);
        p_state.compiler.b_eq(label);
    }
} // shade
