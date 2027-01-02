//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../processor_features.hpp"

#include <asmjit/host.h>

namespace shade {
    processor_features processor_features::detect() {
        const auto &features = asmjit::CpuInfo::host().features().x86();

        return {.supports_code = features.has_avx(), .supports_simd = features.has_avx2()};
    }
} // shade
