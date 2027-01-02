//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "secret_memory.hpp"

namespace shade {
    void secret_memory::wipe(const std::span<uint8_t> bytes) {
        volatile uint8_t *const target = bytes.data();

        for (size_t i = 0; i < bytes.size(); ++i) {
            target[i] = 0;
        }
    }

    bool secret_memory::equals(const std::span<const uint8_t> a, const std::span<const uint8_t> b) {
        if (a.size() != b.size()) {
            return false;
        }

        //without `volatile`, the compiler could stop at the first difference
        volatile uint8_t differences = 0;

        for (size_t i = 0; i < a.size(); ++i) {
            differences = differences | (a[i] ^ b[i]);
        }

        return differences == 0;
    }
} // shade
