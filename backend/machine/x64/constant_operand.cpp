//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "constant_operand.hpp"

#include <cstdint>
#include <limits>

#include <asmjit/x86.h>

#include "../machine_state.hpp"

namespace shade {
    namespace {
        /// The value with the sign of its type, because an instruction extends its constant in that way.
        int64_t extend(const machine_type type, const uint64_t bits) {
            switch (type) {
                case machine_type::i8:
                    return static_cast<int8_t>(bits);
                case machine_type::i16:
                    return static_cast<int16_t>(bits);
                case machine_type::i32:
                    return static_cast<int32_t>(bits);
                default:
                    return static_cast<int64_t>(bits);
            }
        }
    }

    asmjit::Operand constant_operand::create(machine_state &state, const machine_type type, const machine_constant constant) {
        const int64_t value = extend(type, constant.bits);

        if (value >= std::numeric_limits<int32_t>::min() && value <= std::numeric_limits<int32_t>::max()) {
            return asmjit::Imm(value);
        }

        const auto result = state.compiler.new_gp64();
        state.compiler.mov(result, value);

        return result;
    }
} // shade
