//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_PROCESSOR_FEATURES_HPP
#define SHADE_PROCESSOR_FEATURES_HPP

namespace shade {
    /// What this processor can do, as far as not every processor of its kind can. See /docs/compiler/code-generation/simd.md#registers-and-processors.
    struct processor_features {
        /// Whether the code for SIMD values can run.
        bool supports_simd = false;

        /// Also takes into account whether the operating system keeps the registers.
        [[nodiscard]] static processor_features detect();
    };
} // shade

#endif //SHADE_PROCESSOR_FEATURES_HPP
