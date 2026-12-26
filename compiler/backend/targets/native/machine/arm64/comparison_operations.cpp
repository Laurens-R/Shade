//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../comparison_operations.hpp"

#include <utility>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "constant_operand.hpp"

namespace shade {
    namespace {
        using asmjit::a64::CondCode;

        CondCode get_condition(const integer_comparison kind) {
            switch (kind) {
                case integer_comparison::equal: return CondCode::kEQ;
                case integer_comparison::not_equal: return CondCode::kNE;
                case integer_comparison::less_signed: return CondCode::kLT;
                case integer_comparison::less_equal_signed: return CondCode::kLE;
                case integer_comparison::less_unsigned: return CondCode::kLO;
                case integer_comparison::less_equal_unsigned: return CondCode::kLS;
            }

            std::unreachable();
        }

        CondCode get_condition(const float_comparison kind) {
            //these conditions are false after a comparison with NaN, except for NE
            switch (kind) {
                case float_comparison::equal: return CondCode::kEQ;
                case float_comparison::not_equal: return CondCode::kNE;
                case float_comparison::less: return CondCode::kMI;
                case float_comparison::less_equal: return CondCode::kLS;
            }

            std::unreachable();
        }

        /// The register with all of its 32 or 64 bits defined.
        asmjit::a64::Gp extend(machine_state &state, const machine_register value, const bool is_signed) {
            const auto source = processor_registers::get_integer(value);

            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return source;
            }

            const auto extended = state.compiler.new_gp32();

            if (value.type == machine_type::i8) {
                is_signed ? state.compiler.sxtb(extended, source) : state.compiler.uxtb(extended, source);
            } else {
                is_signed ? state.compiler.sxth(extended, source) : state.compiler.uxth(extended, source);
            }

            return extended;
        }

        bool is_signed(const integer_comparison kind) {
            return kind == integer_comparison::less_signed || kind == integer_comparison::less_equal_signed;
        }

        void set_flags(machine_state &state, const integer_comparison kind, const machine_register left, const machine_register right) {
            const auto extended_left = extend(state, left, is_signed(kind));
            const auto extended_right = extend(state, right, is_signed(kind));

            state.compiler.cmp(extended_left, extended_right);
        }

        void set_flags(machine_state &state, const integer_comparison kind, const machine_register left, const machine_constant right) {
            const auto extended_left = extend(state, left, is_signed(kind));

            state.compiler.emit(asmjit::a64::Inst::kIdCmp, extended_left, constant_operand::create(state, left.type, right, is_signed(kind)));
        }

        /// Chooses with the flags that have just been set.
        void select_with_flags(machine_state &state, const CondCode condition, const value_selection &values) {
            if (is_floating_point(values.result.type)) {
                state.compiler.fcsel(processor_registers::get_float(values.result), processor_registers::get_float(values.if_true), processor_registers::get_float(values.if_false), condition);
            } else {
                state.compiler.csel(processor_registers::get_integer(values.result), processor_registers::get_integer(values.if_true), processor_registers::get_integer(values.if_false), condition);
            }
        }
    }

    comparison_operations::comparison_operations(machine_state &state) : p_state(state) {
    }

    void comparison_operations::compare(const integer_comparison kind, const machine_register result, const machine_register left, const machine_register right) const {
        set_flags(p_state, kind, left, right);
        p_state.compiler.cset(processor_registers::get_integer(result), get_condition(kind));
    }

    void comparison_operations::compare(const integer_comparison kind, const machine_register result, const machine_register left, const machine_constant right) const {
        set_flags(p_state, kind, left, right);
        p_state.compiler.cset(processor_registers::get_integer(result), get_condition(kind));
    }

    void comparison_operations::compare(const float_comparison kind, const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.fcmp(processor_registers::get_float(left), processor_registers::get_float(right));
        p_state.compiler.cset(processor_registers::get_integer(result), get_condition(kind));
    }

    void comparison_operations::jump_if(const integer_comparison kind, const machine_register left, const machine_register right, const machine_label target) const {
        set_flags(p_state, kind, left, right);
        p_state.compiler.b(get_condition(kind), asmjit::Label(target.number));
    }

    void comparison_operations::jump_if(const integer_comparison kind, const machine_register left, const machine_constant right, const machine_label target) const {
        set_flags(p_state, kind, left, right);
        p_state.compiler.b(get_condition(kind), asmjit::Label(target.number));
    }

    void comparison_operations::jump_if(const float_comparison kind, const machine_register left, const machine_register right, const machine_label target) const {
        p_state.compiler.fcmp(processor_registers::get_float(left), processor_registers::get_float(right));
        p_state.compiler.b(get_condition(kind), asmjit::Label(target.number));
    }

    void comparison_operations::select(const machine_register condition, const value_selection &values) const {
        //the other bits of an i8 are not defined
        p_state.compiler.tst(processor_registers::get_integer(condition), 1);
        select_with_flags(p_state, CondCode::kNE, values);
    }

    void comparison_operations::select_if(const integer_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        set_flags(p_state, kind, left, right);
        select_with_flags(p_state, get_condition(kind), values);
    }

    void comparison_operations::select_if(const integer_comparison kind, const machine_register left, const machine_constant right, const value_selection &values) const {
        set_flags(p_state, kind, left, right);
        select_with_flags(p_state, get_condition(kind), values);
    }

    void comparison_operations::select_if(const float_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        p_state.compiler.fcmp(processor_registers::get_float(left), processor_registers::get_float(right));
        select_with_flags(p_state, get_condition(kind), values);
    }
} // shade
