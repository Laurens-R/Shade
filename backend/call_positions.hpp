//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALL_POSITIONS_HPP
#define SHADE_CALL_POSITIONS_HPP

#include <cstdint>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>

#include "machine/machine_code.hpp"
#include "machine/machine_label.hpp"

namespace shade {
    /// The position in the source of each call. See /docs/compiler/code-generation/backend.md#position-of-a-call.
    class call_positions {
        private:
            struct labelled_call {
                machine_label label;
                bytecode_position position;
            };

            struct placed_call {
                uint64_t address = 0;
                bytecode_position position;
            };

            std::vector<labelled_call> p_labelled_calls;
            /// In the order of the addresses.
            std::vector<placed_call> p_placed_calls;

        public:
            /// The label is in the code after the call, before any other call.
            void add(machine_label label, const bytecode_position &position);
            /// Looks up the addresses of the labels. The code must be finished.
            void place(const machine_code &code);
            /// The position of the call that returns to the address.
            [[nodiscard]] bytecode_position find(uint64_t return_address) const;
    };
} // shade

#endif //SHADE_CALL_POSITIONS_HPP
