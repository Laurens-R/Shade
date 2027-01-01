//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "unaligned_copy_pass.hpp"

namespace shade {
    namespace Inst = asmjit::x86::Inst;

    unaligned_copy_pass::unaligned_copy_pass(asmjit::BaseCompiler &compiler) : FuncPass(compiler, "unaligned_copy_pass") {
    }

    asmjit::Error unaligned_copy_pass::run_on_function(asmjit::axl::Arena &, asmjit::Logger *, asmjit::FuncNode *const function) {
        for (asmjit::BaseNode *node = function; node != function->end_node(); node = node->next()) {
            if (!node->is_inst()) {
                continue;
            }

            auto &instruction = *node->as<asmjit::InstNode>();

            //a copy between registers does not need an address
            if (instruction.real_id() == Inst::kIdVmovaps && (instruction.op(0).is_mem() || instruction.op(1).is_mem())) {
                instruction.set_inst_id(Inst::kIdVmovups);
            }
        }

        return asmjit::Error::kOk;
    }
} // shade
