//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_FINGERPRINT_HPP
#define SHADE_BYTECODE_FINGERPRINT_HPP

#include <cstdint>

namespace shade {
    /// Tells whether two builds of the toolset give the same meaning to the numbers in the bytecode. See /docs/compiler/code-generation/bytecode-file.md#versions.
    class bytecode_fingerprint {
        public:
            /// The fingerprint of this build.
            static uint64_t calculate();
    };
} // shade

#endif //SHADE_BYTECODE_FINGERPRINT_HPP
