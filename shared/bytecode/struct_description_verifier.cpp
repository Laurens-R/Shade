//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "struct_description_verifier.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "bytecode_type.hpp"
#include "host_function_verifier.hpp"

namespace shade {
    namespace {
        const function_signature step_signature = {.parameters = {bytecode_type::address, bytecode_type::i64}};
    }

    std::optional<std::string> struct_description_verifier::check_function(const bytecode_program &program, const function_number function, const function_signature &signature, const std::string_view name) {
        if (get_index(function) >= program.functions.size()) {
            return std::format("The {} does not exist.", name);
        }

        if (program.functions[get_index(function)].signature != signature) {
            return std::format("The {} has the wrong parameters or results.", name);
        }

        return std::nullopt;
    }

    std::optional<std::string> struct_description_verifier::check_constructor(const bytecode_program &program, const constructor_description &constructor) {
        if (!constructor.function) {
            return program.is_debug_build ? std::optional<std::string>("A constructor has no function.") : std::nullopt;
        }

        if (get_index(*constructor.function) >= program.functions.size()) {
            return "A constructor does not exist.";
        }

        const auto &signature = program.functions[get_index(*constructor.function)].signature;
        const size_t parameter_count = constructor.parameter_types.size();

        if (signature.parameters.empty() || signature.parameters.front() != bytecode_type::address || !signature.results.empty()) {
            return "A constructor must have the address of the new value as its first parameter, and no results.";
        }

        //a value is in one or two registers
        if (const size_t register_count = signature.parameters.size() - 1; register_count < parameter_count || register_count > 2 * parameter_count) {
            return "The number of parameters of a constructor does not fit its function.";
        }

        return std::nullopt;
    }

    std::optional<std::string> struct_description_verifier::check_struct(const bytecode_program &program, const struct_description &type) {
        //a release build can have removed each of these functions
        if (type.step_function ? type.step_count == 0 : type.step_count > 0 && program.is_debug_build) {
            return "There must be a step function if there are steps, and only then.";
        }

        if (type.zero_value_function ? !type.has_zero_value : type.has_zero_value && program.is_debug_build) {
            return "There must be a function for the zero value if the struct has one, and only then.";
        }

        if (type.step_function) {
            if (auto error = check_function(program, *type.step_function, step_signature, "step function")) {
                return error;
            }
        }

        for (const auto &constructor : type.constructors) {
            if (auto error = check_constructor(program, constructor)) {
                return error;
            }
        }

        return type.zero_value_function ? check_function(program, *type.zero_value_function, {.parameters = {bytecode_type::address}}, "function for the zero value") : std::nullopt;
    }

    std::optional<std::string> struct_description_verifier::check_release_functions(const bytecode_program &program) {
        //a release build only has the step function of a struct that the program exchanges with the host, which must then be able to release it
        const bool needs_release = std::ranges::any_of(program.structs, [](const struct_description &type) { return type.step_function.has_value(); });

        for (const auto &[function, name] : {std::pair{program.release_object_function, "function that releases an object"}, std::pair{program.release_value_function, "function that releases a value"}}) {
            if (!function) {
                if (needs_release) {
                    return std::format("The {} is missing.", name);
                }

                continue;
            }

            if (auto error = check_function(program, *function, {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}}, name)) {
                return error;
            }
        }

        if (!program.release_object_function && (!program.function_types.empty() || (program.is_debug_build && host_function_verifier::uses_function_value(program)))) {
            return "The function that releases an object is missing.";
        }

        if (program.release_function_value_function) {
            if (auto error = check_function(program, *program.release_function_value_function, {.parameters = {bytecode_type::address}}, "function that releases a function value")) {
                return error;
            }
        }

        for (const auto &[function, name] : {std::pair{program.share_text_function, "function that shares a text"}, std::pair{program.release_text_function, "function that releases a text"}}) {
            if (!function) {
                continue;
            }

            if (auto error = check_function(program, *function, {.parameters = {bytecode_type::address}}, name)) {
                return error;
            }
        }

        if (program.release_host_value_function) {
            return check_function(program, *program.release_host_value_function, step_signature, "function that releases a value of the host");
        }

        if (!program.function_types.empty()) {
            return "The function that releases a value of the host is missing.";
        }

        return std::nullopt;
    }

    std::optional<std::string> struct_description_verifier::find_error(const bytecode_program &program) {
        for (const auto &type : program.structs) {
            if (const auto error = check_struct(program, type)) {
                return std::format("Struct \"{}\": {}", type.path, *error);
            }
        }

        return check_release_functions(program);
    }
} // shade
