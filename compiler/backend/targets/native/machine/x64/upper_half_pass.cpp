//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "upper_half_pass.hpp"

#include <algorithm>
#include <cstdint>

namespace shade {
    namespace Inst = asmjit::x86::Inst;

    upper_half_pass::upper_half_pass(asmjit::BaseCompiler &compiler) : FuncPass(compiler, "upper_half_pass") {
    }

    bool upper_half_pass::has_wide_argument(const asmjit::FuncDetail &detail) {
        for (uint32_t index = 0; index < detail.arg_count(); index++) {
            if (asmjit::TypeUtils::is_vec256(detail.arg(index).type_id())) {
                return true;
            }
        }

        return false;
    }

    bool upper_half_pass::has_wide_result(const asmjit::FuncDetail &detail) {
        return std::ranges::any_of(detail.ret_pack()._values, [](const asmjit::FuncValue &value) {
            return asmjit::TypeUtils::is_vec256(value.type_id());
        });
    }

    bool upper_half_pass::uses_upper_half(const asmjit::FuncNode &function) {
        if (has_wide_argument(function.detail())) {
            return true;
        }

        for (const asmjit::BaseNode *node = &function; node != function.end_node(); node = node->next()) {
            //also if nothing uses the result of the call
            if (node->is_invoke() && has_wide_result(node->as<asmjit::InvokeNode>()->detail())) {
                return true;
            }

            if (node->is_inst() && std::ranges::any_of(node->as<asmjit::InstNode>()->operands(), [](const asmjit::Operand &operand) { return operand.is_vec256(); })) {
                return true;
            }
        }

        return false;
    }

    asmjit::Error upper_half_pass::run_on_function(asmjit::axl::Arena &, asmjit::Logger *, asmjit::FuncNode *const function) {
        if (!uses_upper_half(*function)) {
            return asmjit::Error::kOk;
        }

        auto *const cursor = cc().cursor();
        const bool returns_wide_value = has_wide_result(function->detail());

        for (asmjit::BaseNode *node = function; node != function->end_node(); node = node->next()) {
            const bool is_call = node->is_invoke() && !has_wide_argument(node->as<asmjit::InvokeNode>()->detail());
            const bool is_return = !returns_wide_value && node->is_inst() && node->as<asmjit::InstNode>()->real_id() == Inst::kIdRet;

            if (!is_call && !is_return) {
                continue;
            }

            cc().set_cursor(node->prev());

            if (const auto error = cc().emit(Inst::kIdVzeroupper); error != asmjit::Error::kOk) {
                return error;
            }
        }

        cc().set_cursor(cursor);

        return asmjit::Error::kOk;
    }
} // shade
