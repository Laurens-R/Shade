//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "parameter_passing.hpp"

#include <shared/limits.hpp>

#include "../machine/shared_slot.hpp"
#include "register_types.hpp"

namespace shade {
    size_t parameter_passing::get_direct_count(const size_t parameter_count) {
        constexpr size_t maximum_count = limits::maximum_direct_parameter_count;

        //the last parameter is then the address of the others
        return parameter_count > maximum_count ? maximum_count - 1 : parameter_count;
    }

    machine_signature parameter_passing::get_machine_signature(const function_signature &signature) {
        const size_t direct_count = get_direct_count(signature.parameters.size());
        machine_signature result;

        for (size_t index = 0; index < direct_count; index++) {
            result.parameters.push_back(get_machine_type(signature.parameters[index]));
        }

        if (direct_count < signature.parameters.size()) {
            result.parameters.push_back(machine_type::i64);
        }

        for (const auto type : signature.results) {
            result.results.push_back(get_machine_type(type));
        }

        return result;
    }

    uint32_t parameter_passing::get_slot_size(const size_t argument_count) {
        return static_cast<uint32_t>((argument_count - get_direct_count(argument_count)) * sizeof(uint64_t));
    }

    std::vector<machine_register> parameter_passing::pass_arguments(const machine_code &code, const std::vector<machine_register> &arguments) {
        const size_t direct_count = get_direct_count(arguments.size());

        if (direct_count == arguments.size()) {
            return arguments;
        }

        const auto slot = code.functions.get_shared_slot(shared_slot::memory_arguments, get_slot_size(arguments.size()), alignof(uint64_t));
        const auto address = code.values.create_register(machine_type::i64);
        code.values.slot_address(address, slot);

        for (size_t index = direct_count; index < arguments.size(); index++) {
            code.values.store(address, static_cast<int64_t>((index - direct_count) * sizeof(uint64_t)), arguments[index]);
        }

        std::vector result(arguments.begin(), arguments.begin() + static_cast<std::ptrdiff_t>(direct_count));
        result.push_back(address);

        return result;
    }

    std::vector<machine_register> parameter_passing::receive_parameters(const machine_code &code, const function_signature &signature, const std::vector<machine_register> &parameters) {
        const size_t direct_count = get_direct_count(signature.parameters.size());

        if (direct_count == signature.parameters.size()) {
            return parameters;
        }

        std::vector result(parameters.begin(), parameters.end() - 1);

        for (size_t index = direct_count; index < signature.parameters.size(); index++) {
            const auto parameter = code.values.create_register(get_machine_type(signature.parameters[index]));
            code.values.load(parameter, parameters.back(), static_cast<int64_t>((index - direct_count) * sizeof(uint64_t)));
            result.push_back(parameter);
        }

        return result;
    }
} // shade
