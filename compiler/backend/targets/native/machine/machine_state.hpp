//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_STATE_HPP
#define SHADE_MACHINE_STATE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <asmjit/host.h>

#include "code_memory.hpp"
#include "execution_state.hpp"
#include "machine_slot.hpp"
#include "shared_slot.hpp"

namespace shade {
    /// Everything of `asmjit` that the operations share. Only the machine layer includes this header.
    struct machine_state : asmjit::ErrorHandler {
        std::unique_ptr<code_memory> memory = std::make_unique<code_memory>();
        asmjit::CodeHolder holder;
        asmjit::host::Compiler compiler;
        execution_state &execution;
        /// Then x64 uses the newer form of every floating-point instruction. See /docs/compiler/code-generation/simd.md#two-kinds-of-instructions-on-x64.
        bool uses_simd;
        asmjit::Label enter;
        asmjit::Label leave;
        /// The registers of `asmjit` from this index on belong to the function that is generated now.
        size_t function_register_index = 0;
        /// The shared slots that the function that is generated now has already.
        std::array<std::optional<machine_slot>, shared_slot_count> shared_slots{};
        /// Where the code starts, after it became executable.
        uint64_t base_address = 0;
        asmjit::Error first_error = asmjit::Error::kOk;
        std::string first_error_message;

        machine_state(execution_state &execution, bool uses_simd);

        /// Only stores the error, because an exception cannot pass through `asmjit`.
        void handle_error(asmjit::Error error, const char *message, asmjit::BaseEmitter *origin) override;

        /// Throws the first error of `asmjit`, if there was one.
        void throw_error() const;
    };
} // shade

#endif //SHADE_MACHINE_STATE_HPP
