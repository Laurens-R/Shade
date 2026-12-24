//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../control_operations.hpp"

#include "../machine_state.hpp"
#include "../machine_type.hpp"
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
        p_state.compiler.jmp(asmjit::Label(target.number));
    }

    void control_operations::jump_if_true(const machine_register condition, const machine_label target) const {
        auto value = processor_registers::get_integer(condition);

        if (condition.type == machine_type::i8) {
            value = value.r8();
        } else if (condition.type == machine_type::i16) {
            value = value.r16();
        }

        p_state.compiler.test(value, value);
        p_state.compiler.jnz(asmjit::Label(target.number));
    }
} // shade
