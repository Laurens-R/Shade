//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "stack_parameter_pass.hpp"

#include <cstdint>

namespace shade {
    using namespace asmjit::a64;

    stack_parameter_pass::stack_parameter_pass(asmjit::BaseCompiler &compiler) : FuncPass(compiler, p_name) {
    }

    asmjit::Error stack_parameter_pass::prepare_compiler(asmjit::BaseCompiler &compiler) {
        return compiler.pass_by_name(p_name) == nullptr ? compiler.add_pass<stack_parameter_pass>() : asmjit::Error::kOk;
    }

    asmjit::Error stack_parameter_pass::run_on_function(asmjit::axl::Arena &, asmjit::Logger *, asmjit::FuncNode *const function) {
        const auto &frame = function->frame();

        if (!frame.has_preserved_fp()) {
            return asmjit::Error::kOk;
        }

        //the frame pointer is the address of the saved registers, and the parameters come after all of these
        const int64_t correction = int64_t{frame.push_pop_save_size()} - frame.sa_offset_from_sa();

        for (asmjit::BaseNode *node = function; node != function->end_node(); node = node->next()) {
            if (!node->is_inst()) {
                continue;
            }

            for (auto &operand : node->as<asmjit::InstNode>()->operands()) {
                //nothing else uses the frame pointer as an address, also not `return_address`
                if (operand.is_mem() && operand.as<Mem>().has_base_reg() && operand.as<Mem>().base_id() == x29.id()) {
                    operand.as<Mem>().add_offset(correction);
                }
            }
        }

        return asmjit::Error::kOk;
    }
} // shade
