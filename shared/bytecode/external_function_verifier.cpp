//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "external_function_verifier.hpp"

#include <cstddef>

#include <shared/limits.hpp>

#include "bytecode_type.hpp"
#include "c_signature.hpp"
#include "c_type.hpp"
#include "c_type_verifier.hpp"
#include "function_signature.hpp"

namespace shade {
    std::optional<std::string> external_function_verifier::check_signature(const external_function &function) {
        const auto &signature = function.signature;
        const auto &c_signature = function.c_signature;
        const size_t first_parameter = c_signature.has_result_in_memory() ? 1 : 0;
        const size_t result_count = c_signature.result && !c_signature.has_result_in_memory() ? 1 : 0;
        size_t value_count = c_signature.has_result_in_memory() ? limits::c_struct_value_count : 0;

        for (const auto &parameter : c_signature.parameters) {
            value_count += c_type_verifier::get_value_count(parameter);
        }

        if (value_count > limits::maximum_c_value_count) {
            return "A function of C has too many parameters.";
        }

        if (signature.parameters.size() != first_parameter + c_signature.parameters.size() || signature.results.size() != result_count) {
            return "The signature for C must have the same number of parameters and results.";
        }

        if (first_parameter > 0 && signature.parameters.front() != bytecode_type::address) {
            return "The first parameter must be the address for the struct that a function of C returns.";
        }

        for (size_t index = 0; index < c_signature.parameters.size(); ++index) {
            const auto &parameter = c_signature.parameters[index];

            if (signature.parameters[first_parameter + index] != get_register_type(parameter.type)) {
                return "The parameters of the signature for C must fit the registers.";
            }

            if (auto error = c_type_verifier::find_error(parameter)) {
                return error;
            }
        }

        if (result_count > 0 && signature.results.front() != get_register_type(c_signature.result->type)) {
            return "The result of the signature for C must fit the register.";
        }

        return c_signature.result ? c_type_verifier::find_error(*c_signature.result) : std::nullopt;
    }

    std::optional<std::string> external_function_verifier::check_libraries(const external_function &function) {
        if (function.libraries.empty()) {
            return "A function of C must have a library.";
        }

        for (size_t index = 0; index < function.libraries.size(); ++index) {
            for (size_t other = index + 1; other < function.libraries.size(); ++other) {
                if (function.libraries[index].only_for == function.libraries[other].only_for) {
                    return "A function of C has two libraries for the same platform.";
                }
            }
        }

        return std::nullopt;
    }

    std::optional<std::string> external_function_verifier::find_error(const external_function &function) {
        if (function.signature.has_object) {
            return "An external function cannot have an object parameter.";
        }

        if (function.kind == external_function_kind::host_value_release && function.signature != function_signature{.parameters = {bytecode_type::address}}) {
            return "The function that releases a value of the host must have one address as its parameter, and no results.";
        }

        //the types of the other functions of the host are checked with everything that the host exchanges
        if (function.kind != external_function_kind::c_library) {
            //with variable arguments, a call could pass more than the function of the host has room for
            return function.c_signature == c_signature{} ? std::nullopt : std::optional<std::string>("Only a function of C can have a signature for C.");
        }

        if (auto error = check_signature(function)) {
            return error;
        }

        return check_libraries(function);
    }
} // shade
