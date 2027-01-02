//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SECRET_MEMORY_HPP
#define SHADE_SECRET_MEMORY_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace shade {
    /// Memory with something that nobody may know.
    class secret_memory {
        public:
            /// Overwrites the bytes, also if the compiler sees that nothing reads them afterwards.
            static void wipe(std::span<uint8_t> bytes);

            /// Takes the same time wherever the first difference is. Only a different length is visible.
            [[nodiscard]] static bool equals(std::span<const uint8_t> a, std::span<const uint8_t> b);
    };

    /// Is overwritten at the end.
    template <size_t size>
    struct secret_bytes {
        std::array<uint8_t, size> bytes = {};

        secret_bytes() = default;

        secret_bytes(const secret_bytes &) = delete;

        secret_bytes &operator=(const secret_bytes &) = delete;

        ~secret_bytes() {
            secret_memory::wipe(bytes);
        }
    };
} // shade

#endif //SHADE_SECRET_MEMORY_HPP
