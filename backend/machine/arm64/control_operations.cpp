//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../control_operations.hpp"

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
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
        p_state.compiler.tst(processor_registers::get_integer(condition), 0xFF);
        p_state.compiler.b_ne(asmjit::Label(target.number));
    }
} // shade
