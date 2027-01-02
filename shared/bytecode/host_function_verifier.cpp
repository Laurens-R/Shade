//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "host_function_verifier.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <utility>

#include <shared/spelling.hpp>

#include "callable_function.hpp"
#include "constructor_description.hpp"
#include "declared_type.hpp"
#include "enum_description.hpp"
#include "external_function.hpp"
#include "field_description.hpp"
#include "function_type_description.hpp"
#include "struct_description.hpp"

namespace shade {
    namespace {
        constexpr std::array<std::pair<std::string_view, bytecode_type>, 12> number_types = {{
            {spelling::types::signed_int_8, bytecode_type::i8},
            {spelling::types::signed_int_16, bytecode_type::i16},
            {spelling::types::signed_int_32, bytecode_type::i32},
            {spelling::types::signed_int_64, bytecode_type::i64},
            {spelling::types::unsigned_int_8, bytecode_type::i8},
            {spelling::types::unsigned_int_16, bytecode_type::i16},
            {spelling::types::unsigned_int_32, bytecode_type::i32},
            {spelling::types::unsigned_int_64, bytecode_type::i64},
            {spelling::types::float_32, bytecode_type::f32},
            {spelling::types::float_64, bytecode_type::f64},
            {spelling::types::boolean, bytecode_type::boolean},
            {spelling::types::character, bytecode_type::i32}
        }};
    }

    std::optional<std::vector<bytecode_type>> host_function_verifier::find_registers(const bytecode_program &program, const std::string_view type) {
        const auto value = declared_type::describe(type);

        if (value.is_function) {
            return std::vector{bytecode_type::address, bytecode_type::address};
        }

        if (value.is_reference || (value.name == spelling::types::keyword_string && !value.is_pointer && !value.is_fixed_array)) {
            return std::vector{bytecode_type::address, bytecode_type::i64};
        }

        if (value.is_pointer || is_in_memory(program, type)) {
            return std::vector{bytecode_type::address};
        }

        const auto enumeration = std::ranges::find(program.enums, value.name, &enum_description::path);
        const auto name = enumeration == program.enums.end() ? value.name : std::string_view(enumeration->integer_type);
        const auto number = std::ranges::find(number_types, name, &std::pair<std::string_view, bytecode_type>::first);

        return number == number_types.end() ? std::nullopt : std::optional(std::vector{number->second});
    }

    bool host_function_verifier::is_in_memory(const bytecode_program &program, const std::string_view type) {
        const auto value = declared_type::describe(type);

        return !value.is_reference && !value.is_pointer && !value.is_function && (value.is_fixed_array || std::ranges::contains(program.structs, value.name, &struct_description::path));
    }

    std::optional<std::string> host_function_verifier::check_signature(const bytecode_program &program, const function_declaration &declaration, const function_signature &signature, std::vector<bytecode_type> first_registers, const bool has_object) {
        function_signature expected = {.parameters = std::move(first_registers), .has_object = has_object};

        if (!declaration.return_type.empty()) {
            const auto registers = find_registers(program, declaration.return_type);

            if (!registers) {
                return std::format("The type `{}` does not exist.", declaration.return_type);
            }

            (is_in_memory(program, declaration.return_type) ? expected.parameters : expected.results).append_range(*registers);
        }

        for (const auto &type : declaration.parameter_types) {
            const auto registers = find_registers(program, type);

            if (!registers) {
                return std::format("The type `{}` does not exist.", type);
            }

            expected.parameters.append_range(*registers);
        }

        if (signature != expected) {
            return "The signature does not fit the types of the declaration.";
        }

        return std::nullopt;
    }

    bool host_function_verifier::uses_function_value(const bytecode_program &program) {
        //no path contains a parenthesis
        const auto function_start = std::format("{}{}", spelling::functions::keyword_func, spelling::functions::begin_arguments);
        const auto is_used_in = [&](const std::string &type) { return type.contains(function_start); };
        const auto is_used_by = [&](const function_declaration &declaration) { return is_used_in(declaration.return_type) || std::ranges::any_of(declaration.parameter_types, is_used_in); };
        const auto is_used_by_constructor = [&](const constructor_description &constructor) { return std::ranges::any_of(constructor.parameter_types, is_used_in); };

        return std::ranges::any_of(program.external_functions, is_used_by, &external_function::declaration)
            || std::ranges::any_of(program.callable_functions, is_used_by, &callable_function::declaration)
            || std::ranges::any_of(program.structs, [&](const struct_description &type) {
                return std::ranges::any_of(type.fields, is_used_in, &field_description::type) || std::ranges::any_of(type.constructors, is_used_by_constructor);
            });
    }

    std::optional<std::string> host_function_verifier::find_error(const bytecode_program &program) {
        for (const auto &function : program.external_functions) {
            const bool is_value_call = function.kind == external_function_kind::host_value_call;

            if (function.kind != external_function_kind::host && !is_value_call) {
                continue;
            }

            //the object comes first, so that everything after it is the same as for a function of the host
            const auto first_registers = is_value_call ? std::vector{bytecode_type::address} : std::vector<bytecode_type>();

            if (const auto error = check_signature(program, function.declaration, function.signature, first_registers)) {
                return std::format("External function \"{}\": {}", function.declaration.path, *error);
            }
        }

        for (const auto &[declaration, number] : program.callable_functions) {
            if (const auto error = check_signature(program, declaration, program.functions[get_index(number)].signature)) {
                return std::format("Function \"{}\" for the host: {}", declaration.path, *error);
            }
        }

        for (const auto &type : program.structs) {
            for (const auto &constructor : type.constructors) {
                if (!constructor.function) {
                    continue;
                }

                const auto &signature = program.functions[get_index(*constructor.function)].signature;

                if (const auto error = check_signature(program, {.parameter_types = constructor.parameter_types}, signature, {bytecode_type::address})) {
                    return std::format("Constructor of \"{}\": {}", type.path, *error);
                }
            }
        }

        for (const auto &[name, number] : program.function_types) {
            const auto types = declared_type::split_function(name);

            if (!types) {
                return std::format("The type `{}` for the host is not a function type.", name);
            }

            if (const auto error = check_signature(program, *types, program.functions[get_index(number)].signature, {}, true)) {
                return std::format("Function type `{}` for the host: {}", name, *error);
            }
        }

        return std::nullopt;
    }
} // shade
