//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../comparison_operations.hpp"

#include <utility>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "constant_operand.hpp"
#include "float_selection.hpp"

namespace shade {
    namespace {
        using asmjit::x86::CondCode;

        CondCode get_condition(const integer_comparison kind) {
            switch (kind) {
                case integer_comparison::equal: return CondCode::kE;
                case integer_comparison::not_equal: return CondCode::kNE;
                case integer_comparison::less_signed: return CondCode::kL;
                case integer_comparison::less_equal_signed: return CondCode::kLE;
                case integer_comparison::less_unsigned: return CondCode::kB;
                case integer_comparison::less_equal_unsigned: return CondCode::kBE;
            }

            std::unreachable();
        }

        /// The register with only the bits of its type. A comparison exists for every size.
        asmjit::x86::Gp get_sized_register(const machine_register value) {
            const auto source = processor_registers::get_integer(value);

            switch (value.type) {
                case machine_type::i8: return source.r8();
                case machine_type::i16: return source.r16();
                default: return source;
            }
        }

        void set_flags(machine_state &state, const machine_register left, const machine_register right) {
            state.compiler.cmp(get_sized_register(left), get_sized_register(right));
        }

        void set_flags(machine_state &state, const machine_register left, const machine_constant right) {
            state.compiler.emit(asmjit::x86::Inst::kIdCmp, get_sized_register(left), constant_operand::create(state, left.type, right));
        }

        /// Gives a register that is 0 or 1, for the operands of `set_flags`.
        void compare_integers(machine_state &state, const integer_comparison kind, const machine_register result, const machine_register left, const auto right) {
            auto &compiler = state.compiler;
            const auto value = compiler.new_gp32();

            //set only writes 8 bits, and clearing the register afterwards is not possible
            compiler.mov(value, 0);
            set_flags(state, left, right);
            compiler.set(get_condition(kind), value.r8());
            compiler.mov(processor_registers::get_integer(result), value);
        }

        void compare_numbers(machine_state &state, const machine_register left, const machine_register right) {
            if (left.type == machine_type::f32) {
                state.compiler.ucomiss(processor_registers::get_float(left), processor_registers::get_float(right));
            } else {
                state.compiler.ucomisd(processor_registers::get_float(left), processor_registers::get_float(right));
            }
        }

        /// Whether `less` includes equal numbers. The operands of these comparisons are swapped: the conditions A and AE are false with NaN, but B and BE are not.
        CondCode get_swapped_condition(const float_comparison kind) {
            return kind == float_comparison::less ? CondCode::kA : CondCode::kAE;
        }

        bool is_order(const float_comparison kind) {
            return kind == float_comparison::less || kind == float_comparison::less_equal;
        }

        /// Chooses between integers. The function sets the flags, and returns the condition for the first value.
        void select_integer(machine_state &state, const value_selection &values, const auto &set_condition) {
            auto &compiler = state.compiler;
            //cmov does not exist for 8 bits, and the bits above a smaller type are not defined anyway
            const auto chosen = processor_registers::get_integer(processor_registers::create(state, values.result.type));

            compiler.mov(chosen, processor_registers::get_integer(values.if_false));
            const auto condition = set_condition();
            compiler.cmov(condition, chosen, processor_registers::get_integer(values.if_true));
            compiler.mov(processor_registers::get_integer(values.result), chosen);
        }

        /// Two numbers are different if the flag for equal numbers is not set, or if one of them is NaN. Both conditions therefore replace the value for equal numbers.
        void select_integer_if_equal(machine_state &state, const machine_register left, const machine_register right, const machine_register result, const machine_register if_equal, const machine_register if_different) {
            auto &compiler = state.compiler;
            const auto chosen = processor_registers::get_integer(processor_registers::create(state, result.type));
            const auto different = processor_registers::get_integer(if_different);

            compiler.mov(chosen, processor_registers::get_integer(if_equal));
            compare_numbers(state, left, right);
            compiler.cmov(CondCode::kNE, chosen, different);
            compiler.cmov(CondCode::kP, chosen, different);
            compiler.mov(processor_registers::get_integer(result), chosen);
        }

        /// For the operands of `set_flags`.
        void select_with_integers(machine_state &state, const integer_comparison kind, const machine_register left, const auto right, const value_selection &values) {
            if (is_floating_point(values.result.type)) {
                const auto condition = processor_registers::create(state, machine_type::i8);
                compare_integers(state, kind, condition, left, right);
                float_selection(state).select(condition, values);
                return;
            }

            select_integer(state, values, [&] {
                set_flags(state, left, right);

                return get_condition(kind);
            });
        }
    }

    comparison_operations::comparison_operations(machine_state &state) : p_state(state) {
    }

    void comparison_operations::compare(const integer_comparison kind, const machine_register result, const machine_register left, const machine_register right) const {
        compare_integers(p_state, kind, result, left, right);
    }

    void comparison_operations::compare(const integer_comparison kind, const machine_register result, const machine_register left, const machine_constant right) const {
        compare_integers(p_state, kind, result, left, right);
    }

    void comparison_operations::compare(const float_comparison kind, const machine_register result, const machine_register left, const machine_register right) const {
        auto &compiler = p_state.compiler;
        const auto value = compiler.new_gp32();
        compiler.mov(value, 0);

        if (is_order(kind)) {
            compare_numbers(p_state, right, left);
            compiler.set(get_swapped_condition(kind), value.r8());
        } else {
            const bool is_equal = kind == float_comparison::equal;
            const auto is_ordered = compiler.new_gp32();
            compiler.mov(is_ordered, 0);
            compare_numbers(p_state, left, right);
            //NaN also sets the flag for equal numbers, and is only recognized by the parity flag
            compiler.set(is_equal ? CondCode::kE : CondCode::kNE, value.r8());
            compiler.set(is_equal ? CondCode::kNP : CondCode::kP, is_ordered.r8());

            if (is_equal) {
                compiler.and_(value, is_ordered);
            } else {
                compiler.or_(value, is_ordered);
            }
        }

        compiler.mov(processor_registers::get_integer(result), value);
    }

    void comparison_operations::jump_if(const integer_comparison kind, const machine_register left, const machine_register right, const machine_label target) const {
        set_flags(p_state, left, right);
        p_state.compiler.j(get_condition(kind), asmjit::Label(target.number));
    }

    void comparison_operations::jump_if(const integer_comparison kind, const machine_register left, const machine_constant right, const machine_label target) const {
        set_flags(p_state, left, right);
        p_state.compiler.j(get_condition(kind), asmjit::Label(target.number));
    }

    void comparison_operations::jump_if(const float_comparison kind, const machine_register left, const machine_register right, const machine_label target) const {
        auto &compiler = p_state.compiler;
        const asmjit::Label target_label(target.number);

        if (is_order(kind)) {
            compare_numbers(p_state, right, left);
            compiler.j(get_swapped_condition(kind), target_label);
        } else if (kind == float_comparison::equal) {
            const auto end = compiler.new_label();
            compare_numbers(p_state, left, right);
            compiler.jp(end);
            compiler.je(target_label);
            compiler.bind(end);
        } else {
            compare_numbers(p_state, left, right);
            compiler.jp(target_label);
            compiler.jne(target_label);
        }
    }

    void comparison_operations::select(const machine_register condition, const value_selection &values) const {
        if (is_floating_point(values.result.type)) {
            float_selection(p_state).select(condition, values);
            return;
        }

        select_integer(p_state, values, [&] {
            const auto source = get_sized_register(condition);
            p_state.compiler.test(source, source);

            return CondCode::kNE;
        });
    }

    void comparison_operations::select_if(const integer_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        select_with_integers(p_state, kind, left, right, values);
    }

    void comparison_operations::select_if(const integer_comparison kind, const machine_register left, const machine_constant right, const value_selection &values) const {
        select_with_integers(p_state, kind, left, right, values);
    }

    void comparison_operations::select_if(const float_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        if (left.type == values.result.type) {
            float_selection(p_state).select_if(kind, left, right, values);
        } else if (is_floating_point(values.result.type)) {
            const auto condition = processor_registers::create(p_state, machine_type::i8);
            compare(kind, condition, left, right);
            float_selection(p_state).select(condition, values);
        } else if (is_order(kind)) {
            select_integer(p_state, values, [&] {
                compare_numbers(p_state, right, left);

                return get_swapped_condition(kind);
            });
        } else if (kind == float_comparison::equal) {
            select_integer_if_equal(p_state, left, right, values.result, values.if_true, values.if_false);
        } else {
            select_integer_if_equal(p_state, left, right, values.result, values.if_false, values.if_true);
        }
    }
} // shade
