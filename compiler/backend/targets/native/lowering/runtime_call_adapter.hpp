//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RUNTIME_CALL_ADAPTER_HPP
#define SHADE_RUNTIME_CALL_ADAPTER_HPP

#include <array>
#include <optional>

#include <shared/bytecode/runtime_function.hpp>

#include "../../../runtime_function_table.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_function.hpp"

namespace shade {
    /// Makes one function for each function of the runtime that the program calls, which contains the addresses of that function and of its context. It has the parameters and result of the function, without the context. See /docs/compiler/code-generation/backend.md#checks.
    class runtime_call_adapter {
        private:
            const runtime_function_table &p_table;
            const machine_code &p_code;
            /// With the number of the function as the index.
            std::array<std::optional<machine_function>, runtime_function_count> p_adapters;

            /// The position is the last parameter, if the function stores it.
            static machine_signature get_signature(runtime_function function);
            void lower(const machine_function &adapter, uint64_t address) const;

        public:
            runtime_call_adapter(const runtime_function_table &table, const machine_code &code);

            /// The adapter of this function. Its code is added later. Throws if the table does not have the function.
            const machine_function &get_adapter(runtime_function function);
            /// Adds the code of all adapters. No other function can be in progress.
            void lower() const;
    };
} // shade

#endif //SHADE_RUNTIME_CALL_ADAPTER_HPP
