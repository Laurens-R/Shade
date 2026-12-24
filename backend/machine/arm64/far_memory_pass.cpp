//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "far_memory_pass.hpp"

namespace shade {
    using namespace asmjit::a64;

    namespace {
        /// An instruction has room for this many times the size of its value.
        constexpr int64_t maximum_scaled_offset = 4095;
        /// The part of a distance that a second instruction can add, in the same way as `asmjit` does it.
        constexpr int64_t low_part = 0xFFF;

        //they never contain a parameter, and a function does not have to keep them. The second one is for a store of the first one, which `asmjit` can use to move an argument.
        constexpr Gp first_register = x16;
        constexpr Gp second_register = x17;
    }

    far_memory_pass::far_memory_pass(asmjit::BaseCompiler &compiler) : FuncPass(compiler, "far_memory_pass") {
    }

    void far_memory_pass::reserve_registers(asmjit::FuncNode &function) {
        function.frame().add_unavailable_regs(first_register, second_register);
    }

    uint32_t far_memory_pass::get_access_size(const asmjit::InstNode &instruction) {
        switch (instruction.real_id()) {
            case Inst::kIdLdrb:
            case Inst::kIdLdrsb:
            case Inst::kIdStrb:
                return 1;
            case Inst::kIdLdrh:
            case Inst::kIdLdrsh:
            case Inst::kIdStrh:
                return 2;
            case Inst::kIdLdrsw:
                return 4;
            case Inst::kIdLdr:
            case Inst::kIdStr:
            case Inst::kIdLdr_v:
            case Inst::kIdStr_v:
                return instruction.op(0).as<asmjit::Reg>().size();
            default:
                return 0;
        }
    }

    asmjit::Error far_memory_pass::rewrite(asmjit::InstNode &instruction) {
        const int64_t size = get_access_size(instruction);

        if (size == 0 || !instruction.op(1).is_mem()) {
            return asmjit::Error::kOk;
        }

        auto memory = instruction.op(1).as<Mem>();

        if (!memory.has_base_reg() || memory.base_id() != sp.id() || memory.has_index() || memory.is_pre_or_post()) {
            return asmjit::Error::kOk;
        }

        const int64_t offset = memory.offset();

        if (offset % size == 0 && offset / size <= maximum_scaled_offset) {
            return asmjit::Error::kOk;
        }

        const auto &value = instruction.op(0).as<asmjit::Reg>();
        const auto address = value.is_gp() && value.id() == first_register.id() ? second_register : first_register;
        int64_t remainder = offset & low_part;
        cc().set_cursor(instruction.prev());

        if (const auto error = cc().emit(Inst::kIdAdd, address, sp, asmjit::Imm(offset - remainder)); error != asmjit::Error::kOk) {
            return error;
        }

        if (remainder % size != 0) {
            if (const auto error = cc().emit(Inst::kIdAdd, address, address, asmjit::Imm(remainder)); error != asmjit::Error::kOk) {
                return error;
            }

            remainder = 0;
        }

        instruction.set_op(1, ptr(address, static_cast<int32_t>(remainder)));

        return asmjit::Error::kOk;
    }

    asmjit::Error far_memory_pass::run_on_function(asmjit::axl::Arena &, asmjit::Logger *, asmjit::FuncNode *const function) {
        if ((function->frame()._unavailable_regs[asmjit::RegGroup::kGp] & asmjit::axl::bit_mask<asmjit::RegMask>(first_register.id())) == 0) {
            return asmjit::Error::kOk;
        }

        auto *const cursor = cc().cursor();

        for (asmjit::BaseNode *node = function; node != function->end_node(); node = node->next()) {
            if (!node->is_inst()) {
                continue;
            }

            if (const auto error = rewrite(*node->as<asmjit::InstNode>()); error != asmjit::Error::kOk) {
                return error;
            }
        }

        cc().set_cursor(cursor);

        return asmjit::Error::kOk;
    }
} // shade
