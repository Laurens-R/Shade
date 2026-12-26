//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "runtime_call_adapter.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../../../backend_exception.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_signature.hpp"
#include "../machine/machine_type.hpp"
#include "register_types.hpp"

namespace shade {
    runtime_call_adapter::runtime_call_adapter(const runtime_function_table &table, const machine_code &code) : p_table(table), p_code(code) {
    }

    machine_signature runtime_call_adapter::get_signature(const runtime_function function) {
        const auto &bytecode_signature = shade::get_signature(function);
        machine_signature signature;

        for (const auto type : bytecode_signature.parameters) {
            signature.parameters.push_back(get_machine_type(type));
        }

        if (stores_position(function)) {
            signature.parameters.push_back(machine_type::i64);
        }

        for (const auto type : bytecode_signature.results) {
            signature.results.push_back(get_machine_type(type));
        }

        return signature;
    }

    const machine_function &runtime_call_adapter::get_adapter(const runtime_function function) {
        const auto index = static_cast<size_t>(function);
        auto &adapter = p_adapters[index];

        if (p_table.addresses[index] == 0) {
            throw backend_exception("The program needs the functions of the runtime.");
        }

        if (!adapter) {
            adapter = p_code.functions.create_function(get_signature(function));
        }

        return *adapter;
    }

    void runtime_call_adapter::lower(const machine_function &adapter, const uint64_t address) const {
        auto arguments = p_code.functions.begin_function(adapter);
        const auto function = p_code.values.create_register(machine_type::i64);
        const auto context = p_code.values.create_register(machine_type::i64);
        auto signature = adapter.signature;
        std::vector<machine_register> results;

        for (const auto type : signature.results) {
            results.push_back(p_code.values.create_register(type));
        }

        arguments.insert(arguments.begin(), context);
        signature.parameters.insert(signature.parameters.begin(), machine_type::i64);
        p_code.values.constant(function, address);
        p_code.values.constant(context, reinterpret_cast<uint64_t>(p_table.context));
        p_code.functions.call_address(function, signature, arguments, results);
        p_code.functions.return_values(results);
        p_code.functions.end_function();
    }

    void runtime_call_adapter::lower() const {
        for (size_t index = 0; index < p_adapters.size(); index++) {
            if (p_adapters[index]) {
                lower(*p_adapters[index], p_table.addresses[index]);
            }
        }
    }
} // shade
