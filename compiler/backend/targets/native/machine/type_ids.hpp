//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPE_IDS_HPP
#define SHADE_TYPE_IDS_HPP

#include <asmjit/core.h>

#include "machine_type.hpp"

namespace shade {
    /// The type of `asmjit` for a type of the machine layer. Only the machine layer includes this header.
    constexpr asmjit::TypeId get_type_id(const machine_type type) {
        switch (type) {
            case machine_type::i8:
                return asmjit::TypeId::kInt8;
            case machine_type::i16:
                return asmjit::TypeId::kInt16;
            case machine_type::i32:
                return asmjit::TypeId::kInt32;
            case machine_type::i64:
                return asmjit::TypeId::kInt64;
            case machine_type::f32:
                return asmjit::TypeId::kFloat32;
            case machine_type::f64:
                return asmjit::TypeId::kFloat64;
            case machine_type::simd128:
                return asmjit::TypeId::kFloat32x4;
            case machine_type::simd256:
                return asmjit::TypeId::kFloat32x8;
        }

        return asmjit::TypeId::kVoid;
    }
} // shade

#endif //SHADE_TYPE_IDS_HPP
