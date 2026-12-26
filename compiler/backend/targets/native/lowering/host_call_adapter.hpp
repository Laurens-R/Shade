//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_HOST_CALL_ADAPTER_HPP
#define SHADE_HOST_CALL_ADAPTER_HPP

#include <cstddef>
#include <map>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../../../external_target.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_function.hpp"

namespace shade {
    /// Makes one function for each host function that the program calls, which contains the addresses of that host function. It gets the address of the slot for host calls, and returns an `i32` that is not 0 if the program must end. See /docs/compiler/code-generation/external-functions.md#calling-a-host-function.
    class host_call_adapter {
        private:
            const bytecode_program &p_program;
            const std::vector<external_target> &p_targets;
            const machine_code &p_code;
            /// With the number of the external function as the key.
            std::map<size_t, machine_function> p_adapters;

            void lower(const machine_function &adapter, const host_target &target, const function_signature &signature) const;

        public:
            host_call_adapter(const bytecode_program &program, const std::vector<external_target> &targets, const machine_code &code);

            /// Where the result is in the slot, in bytes. It comes after the parameters.
            static size_t get_result_offset(const function_signature &signature);

            /// The adapter of the external function with this number, which must have a `host_target`. Its code is added later.
            const machine_function &get_adapter(size_t external_function);
            /// Adds the code of all adapters. No other function can be in progress.
            void lower() const;
    };
} // shade

#endif //SHADE_HOST_CALL_ADAPTER_HPP
