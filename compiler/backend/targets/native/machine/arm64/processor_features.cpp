//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../processor_features.hpp"

namespace shade {
    processor_features processor_features::detect() {
        //every processor has the instructions
        return {.supports_code = true, .supports_simd = true};
    }
} // shade
