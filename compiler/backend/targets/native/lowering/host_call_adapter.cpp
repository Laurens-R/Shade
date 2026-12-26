//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "host_call_adapter.hpp"

#include <cstdint>
#include <variant>

#include "../machine/machine_signature.hpp"
#include "../machine/machine_type.hpp"

namespace shade {
    host_call_adapter::host_call_adapter(const bytecode_program &program, const std::vector<external_target> &targets, const machine_code &code) : p_program(program), p_targets(targets), p_code(code) {
    }

    size_t host_call_adapter::get_result_offset(const function_signature &signature) {
        return signature.parameters.size() * sizeof(uint64_t);
    }

    const machine_function &host_call_adapter::get_adapter(const size_t external_function) {
        const auto existing = p_adapters.find(external_function);

        if (existing != p_adapters.end()) {
            return existing->second;
        }

        return p_adapters.emplace(external_function, p_code.functions.create_function({.parameters = {machine_type::i64}, .results = {machine_type::i32}})).first->second;
    }

    void host_call_adapter::lower(const machine_function &adapter, const host_target &target, const function_signature &signature) const {
        const auto arguments = p_code.functions.begin_function(adapter).front();
        const auto function = p_code.values.create_register(machine_type::i64);
        const auto context = p_code.values.create_register(machine_type::i64);
        const auto offset = p_code.values.create_register(machine_type::i64);
        const auto result = p_code.values.create_register(machine_type::i64);
        const auto must_end = p_code.values.create_register(machine_type::i8);
        const auto wide_must_end = p_code.values.create_register(machine_type::i32);

        p_code.values.constant(function, reinterpret_cast<uint64_t>(target.call));
        p_code.values.constant(context, reinterpret_cast<uint64_t>(target.context));
        p_code.values.constant(offset, get_result_offset(signature));
        p_code.integers.add(result, arguments, offset);
        p_code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}, .results = {machine_type::i8}}, {context, arguments, result}, {must_end});
        //the check after every call is shorter if all bits are defined
        p_code.conversions.extend_unsigned(wide_must_end, must_end);
        p_code.functions.return_values({wide_must_end});
        p_code.functions.end_function();
    }

    void host_call_adapter::lower() const {
        for (const auto &[external_function, adapter] : p_adapters) {
            lower(adapter, std::get<host_target>(p_targets[external_function]), p_program.external_functions[external_function].signature);
        }
    }
} // shade
