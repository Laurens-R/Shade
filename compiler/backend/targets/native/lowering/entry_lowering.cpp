//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "entry_lowering.hpp"

#include <cstddef>
#include <cstdint>

#include "parameter_passing.hpp"
#include "register_types.hpp"

namespace shade {
    entry_lowering::entry_lowering(const program_lowering_context &context) : p_context(context) {
    }

    machine_function entry_lowering::lower(const function_signature &signature) const {
        const auto &code = p_context.code;
        auto entry = code.functions.create_function({.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}});
        const auto parameters = code.functions.begin_function(entry);
        std::vector<machine_register> arguments;
        std::vector<machine_register> results;

        for (const auto type : signature.get_argument_types()) {
            const auto argument = code.values.create_register(get_machine_type(type));
            code.values.load(argument, parameters[0], static_cast<int64_t>(arguments.size() * sizeof(uint64_t)));
            arguments.push_back(argument);
        }

        for (const auto type : signature.results) {
            results.push_back(code.values.create_register(get_machine_type(type)));
        }

        code.functions.call_address(parameters[2], parameter_passing::get_machine_signature(signature), parameter_passing::pass_arguments(code, signature, arguments), results);

        //a call from C++ has no place in the source, which is line 0
        const auto label = code.control.create_label();
        code.control.place_label(label);
        p_context.positions.add(label, {});

        for (size_t index = 0; index < results.size(); index++) {
            code.values.store(parameters[1], static_cast<int64_t>(index * sizeof(uint64_t)), results[index]);
        }

        code.functions.return_values({});
        code.functions.end_function();

        return entry;
    }

    std::optional<machine_function> entry_lowering::find_entry(const function_signature &signature) {
        if (signature.has_simd()) {
            return std::nullopt;
        }

        const std::tuple key(signature.parameters, signature.results, signature.has_object);
        const auto existing = p_entries.find(key);

        if (existing != p_entries.end()) {
            return existing->second;
        }

        return p_entries.emplace(key, lower(signature)).first->second;
    }
} // shade
