//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ENTRY_LOWERING_HPP
#define SHADE_ENTRY_LOWERING_HPP

#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../machine/machine_function.hpp"
#include "program_lowering_context.hpp"

namespace shade {
    /// Makes the functions that C++ calls: one for each signature. It gets the address of the arguments, of which the object is the last one, that of the results, and that of the function to call. See /docs/compiler/code-generation/backend.md#calls-from-c.
    class entry_lowering {
        private:
            const program_lowering_context &p_context;
            std::map<std::tuple<std::vector<bytecode_type>, std::vector<bytecode_type>, bool>, machine_function> p_entries;

            [[nodiscard]] machine_function lower(const function_signature &signature) const;

        public:
            explicit entry_lowering(const program_lowering_context &context);

            /// The function for the signature. It is made at the first use. No other function can be in progress. Empty for a signature with a SIMD type, because the host cannot call such a function.
            std::optional<machine_function> find_entry(const function_signature &signature);
    };
} // shade

#endif //SHADE_ENTRY_LOWERING_HPP
