//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_CODE_HPP
#define SHADE_MACHINE_CODE_HPP

#include <cstdint>
#include <memory>

#include "c_call_operations.hpp"
#include "comparison_operations.hpp"
#include "control_operations.hpp"
#include "conversion_operations.hpp"
#include "executable_code.hpp"
#include "execution_state.hpp"
#include "float_operations.hpp"
#include "function_operations.hpp"
#include "integer_operations.hpp"
#include "machine_function.hpp"
#include "machine_label.hpp"
#include "simd_operations.hpp"
#include "value_operations.hpp"

namespace shade {
    struct machine_state;

    /// Makes the machine code of a program. The members give access to the operations of each group, as in `code.integers.add(result, left, right)`. See /docs/compiler/code-generation/machine-layer.md.
    class machine_code {
        private:
            std::unique_ptr<machine_state> p_state;

        public:
            value_operations values;
            integer_operations integers;
            float_operations floats;
            comparison_operations comparisons;
            conversion_operations conversions;
            simd_operations simd;
            control_operations control;
            function_operations functions;
            c_call_operations c_calls;

            /// The code contains the address of the execution state, which must exist as long as the code. Only a program that `uses_simd` can have SIMD registers.
            explicit machine_code(execution_state &execution, bool uses_simd = false);
            ~machine_code();

            //the operations refer to the state of this object
            machine_code(const machine_code &) = delete;
            machine_code &operator=(const machine_code &) = delete;

            /// Makes the code executable. No operations can be added after it.
            [[nodiscard]] executable_code finish();

            //the addresses are only known after `finish`

            [[nodiscard]] uint64_t get_address(machine_label label) const;
            [[nodiscard]] uint64_t get_address(const machine_function &function) const;
    };
} // shade

#endif //SHADE_MACHINE_CODE_HPP
