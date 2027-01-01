//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "parameter_passing.hpp"

#include <algorithm>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/limits.hpp>

#include "../machine/shared_slot.hpp"
#include "register_types.hpp"

namespace shade {
    namespace {
        /// How many of the places for parameters a value takes. It is the same on every platform, so that a program behaves the same everywhere.
        size_t get_place_count(const bytecode_type type) {
            return get_machine_type(type) == machine_type::simd256 ? 2 : 1;
        }

        /// Uses each parameter that is passed in memory, with its index and its distance from the first one. Returns the size of all of them.
        size_t for_each_memory_parameter(const function_signature &signature, const size_t direct_count, const auto &use_parameter) {
            size_t offset = 0;

            for (size_t index = direct_count; index < signature.parameters.size(); index++) {
                use_parameter(index, static_cast<int64_t>(offset));
                offset += std::max(get_size(signature.parameters[index]), sizeof(uint64_t));
            }

            return offset;
        }
    }

    size_t parameter_passing::get_direct_count(const function_signature &signature) {
        constexpr size_t maximum_count = limits::maximum_direct_parameter_count;
        size_t place_count = 0;
        //with the address of the others as the last one
        size_t count_with_address = 0;

        for (const auto type : signature.parameters) {
            place_count += get_place_count(type);
            count_with_address += place_count < maximum_count ? 1 : 0;
        }

        return place_count > maximum_count ? count_with_address : signature.parameters.size();
    }

    machine_signature parameter_passing::get_machine_signature(const function_signature &signature) {
        const size_t direct_count = get_direct_count(signature);
        machine_signature result;

        for (size_t index = 0; index < direct_count; index++) {
            result.parameters.push_back(get_machine_type(signature.parameters[index]));
        }

        if (direct_count < signature.parameters.size()) {
            result.parameters.push_back(machine_type::i64);
        }

        if (signature.has_object) {
            result.parameters.push_back(get_machine_type(bytecode_type::address));
        }

        for (const auto type : signature.results) {
            result.results.push_back(get_machine_type(type));
        }

        return result;
    }

    uint32_t parameter_passing::get_slot_size(const function_signature &signature) {
        return static_cast<uint32_t>(for_each_memory_parameter(signature, get_direct_count(signature), [](size_t, int64_t) {}));
    }

    std::vector<machine_register> parameter_passing::pass_arguments(const machine_code &code, const function_signature &signature, const std::vector<machine_register> &arguments) {
        const size_t direct_count = get_direct_count(signature);

        if (direct_count == signature.parameters.size()) {
            return arguments;
        }

        const auto slot = code.functions.get_shared_slot(shared_slot::memory_arguments, get_slot_size(signature), alignof(uint64_t));
        const auto address = code.values.create_register(machine_type::i64);
        code.values.slot_address(address, slot);

        for_each_memory_parameter(signature, direct_count, [&](const size_t index, const int64_t offset) {
            code.values.store(address, offset, arguments[index]);
        });

        std::vector result(arguments.begin(), arguments.begin() + static_cast<std::ptrdiff_t>(direct_count));
        result.push_back(address);

        if (signature.has_object) {
            result.push_back(arguments.back());
        }

        return result;
    }

    std::vector<machine_register> parameter_passing::receive_parameters(const machine_code &code, const function_signature &signature, const std::vector<machine_register> &parameters) {
        const size_t direct_count = get_direct_count(signature);

        if (direct_count == signature.parameters.size()) {
            return parameters;
        }

        const auto address = parameters[direct_count];
        std::vector result(parameters.begin(), parameters.begin() + static_cast<std::ptrdiff_t>(direct_count));

        for_each_memory_parameter(signature, direct_count, [&](const size_t index, const int64_t offset) {
            const auto parameter = code.values.create_register(get_machine_type(signature.parameters[index]));
            code.values.load(parameter, address, offset);
            result.push_back(parameter);
        });

        if (signature.has_object) {
            result.push_back(parameters.back());
        }

        return result;
    }
} // shade
