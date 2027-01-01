//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../processor_features.hpp"

#include <asmjit/host.h>

namespace shade {
    processor_features processor_features::detect() {
        return {.supports_simd = asmjit::CpuInfo::host().features().x86().has_avx2()};
    }
} // shade
