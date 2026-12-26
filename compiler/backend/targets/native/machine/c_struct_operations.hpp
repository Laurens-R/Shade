//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_STRUCT_OPERATIONS_HPP
#define SHADE_C_STRUCT_OPERATIONS_HPP

#include <cstdint>

#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Reads and writes parts of the memory of a struct. Nothing outside the part is read or changed.
    class c_struct_operations {
        private:
            machine_state &p_state;

        public:
            /// The largest part of a struct in one register. A part that is not an integer goes through the start of the slot `c_copies`, which is free again directly after it.
            static constexpr uint32_t part_size = 8;

            explicit c_struct_operations(machine_state &state);

            /// The size is at most 8. If it is not that of an integer, the result is an `i64` of which the highest bytes are not defined.
            [[nodiscard]] machine_register load_part(machine_register address, uint32_t offset, uint32_t size) const;
            /// Stores the lowest bytes of an `i64`. The size is at most 8.
            void store_part(machine_register address, uint32_t offset, machine_register value, uint32_t size) const;
            void copy(machine_register target, uint32_t target_offset, machine_register source, uint32_t size) const;
    };
} // shade

#endif //SHADE_C_STRUCT_OPERATIONS_HPP
