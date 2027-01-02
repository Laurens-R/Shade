//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "machine_program.hpp"

#include <stdexcept>
#include <utility>

#include <shared/limits.hpp>

#include "leave_reason.hpp"

namespace shade {
    machine_program::machine_program(machine_program_parts parts) : p_parts(std::move(parts)) {
    }

    execution_result machine_program::call(const function_number function, const std::span<const uint64_t> arguments, const std::span<uint64_t> results) {
        const auto &addresses = p_parts.functions[get_index(function)];

        if (!addresses.entry) {
            throw std::invalid_argument("A function with a SIMD type in its signature cannot be called from C++.");
        }

        //who calls a function value does not know whether the function has an object
        const bool has_valid_arguments = arguments.size() == addresses.parameter_count + 1 || (arguments.size() == addresses.parameter_count && !addresses.has_object);

        //the code cannot check this, and would use memory outside the lists
        if (!has_valid_arguments || results.size() != addresses.result_count) {
            throw std::invalid_argument("The number of arguments or results does not fit the function.");
        }

        p_parts.code.run(*addresses.entry, reinterpret_cast<uint64_t>(arguments.data()), reinterpret_cast<uint64_t>(results.data()), addresses.function);

        auto &state = *p_parts.state;
        const uint64_t reason = std::exchange(state.reason, 0);
        const uint64_t detail = state.detail;

        if (reason == 0) {
            return {};
        }

        if (reason == leave_reason::exit) {
            return {.kind = execution_result_kind::exit, .exit_code = static_cast<int32_t>(detail), .error = {}};
        }

        const auto error = leave_reason::get_error(reason);
        const auto position = leave_reason::is_at_caller(reason) ? p_parts.positions.find(detail) : p_parts.failure_positions[detail];

        return {.kind = execution_result_kind::runtime_error, .exit_code = 0, .error = {.kind = error, .position = position}};
    }

    uint64_t machine_program::get_address(const function_number function) const {
        return p_parts.functions[get_index(function)].function;
    }

    bytecode_position machine_program::get_call_position() const {
        const uint64_t address = p_parts.state->call_address;

        return address == 0 ? bytecode_position{} : p_parts.positions.find(address);
    }

    void machine_program::set_stack_limit(const uintptr_t limit) {
        p_parts.state->stack_limit = limit + limits::reserved_stack_size;
    }
} // shade
