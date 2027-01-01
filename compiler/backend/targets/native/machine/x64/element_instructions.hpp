//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ELEMENT_INSTRUCTIONS_HPP
#define SHADE_ELEMENT_INSTRUCTIONS_HPP

#include <utility>

#include <asmjit/x86.h>

#include "../simd_element.hpp"

namespace shade {
    /// The same instruction for each type of elements. One that does not exist is 0, which `asmjit` reports as an error.
    struct element_instructions {
        asmjit::InstId i8 = 0;
        asmjit::InstId i16 = 0;
        asmjit::InstId i32 = 0;
        asmjit::InstId i64 = 0;
        asmjit::InstId f32 = 0;
        asmjit::InstId f64 = 0;

        [[nodiscard]] constexpr asmjit::InstId get(const simd_element element) const {
            switch (element) {
                case simd_element::i8:
                    return i8;
                case simd_element::i16:
                    return i16;
                case simd_element::i32:
                    return i32;
                case simd_element::i64:
                    return i64;
                case simd_element::f32:
                    return f32;
                case simd_element::f64:
                    return f64;
            }

            std::unreachable();
        }
    };

    /// Copies the lowest element of a register to every element.
    inline constexpr element_instructions splat_instructions{.i8 = asmjit::x86::Inst::kIdVpbroadcastb, .i16 = asmjit::x86::Inst::kIdVpbroadcastw, .i32 = asmjit::x86::Inst::kIdVpbroadcastd, .i64 = asmjit::x86::Inst::kIdVpbroadcastq, .f32 = asmjit::x86::Inst::kIdVbroadcastss, .f64 = asmjit::x86::Inst::kIdVbroadcastsd};
} // shade

#endif //SHADE_ELEMENT_INSTRUCTIONS_HPP
