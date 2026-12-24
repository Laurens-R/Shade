//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "host_function_verifier.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "enum_description.hpp"
#include "external_function.hpp"
#include "struct_description.hpp"

namespace shade {
    namespace {
        constexpr std::array<std::pair<std::string_view, bytecode_type>, 11> number_types = {{
            {"i8", bytecode_type::i8},
            {"i16", bytecode_type::i16},
            {"i32", bytecode_type::i32},
            {"i64", bytecode_type::i64},
            {"u8", bytecode_type::i8},
            {"u16", bytecode_type::i16},
            {"u32", bytecode_type::i32},
            {"u64", bytecode_type::i64},
            {"f32", bytecode_type::f32},
            {"f64", bytecode_type::f64},
            {"bool", bytecode_type::boolean}
        }};

        /// What the name of a type says about the value itself, without what an address refers to.
        struct value_type {
            std::string_view name;
            bool is_reference = false;
            bool is_pointer = false;
            bool is_fixed_array = false;
        };

        bool remove_modifier(std::string_view &type, const std::string_view modifier) {
            if (!type.starts_with(modifier)) {
                return false;
            }

            type.remove_prefix(modifier.size());

            return true;
        }

        value_type get_value_type(std::string_view type) {
            std::optional<std::string_view> length;

            //the first brackets belong to the outer array, and the last ones of generic arguments are in front of a `>`
            while (type.ends_with(']')) {
                const auto start = type.rfind('[');

                if (start == std::string_view::npos) {
                    break;
                }

                length = type.substr(start + 1, type.size() - start - 2);
                type = type.substr(0, start);
            }

            if (length) {
                return {.name = type, .is_reference = length->empty(), .is_fixed_array = !length->empty()};
            }

            remove_modifier(type, "owned ");
            remove_modifier(type, "const ");

            if (remove_modifier(type, "ref ")) {
                return {.name = type, .is_reference = true};
            }

            const bool is_pointer = remove_modifier(type, "ptr ");

            return {.name = type, .is_pointer = is_pointer};
        }
    }

    std::optional<std::vector<bytecode_type>> host_function_verifier::find_registers(const bytecode_program &program, const std::string_view type) {
        const auto value = get_value_type(type);

        if (value.is_reference) {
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
        const auto value = get_value_type(type);

        return !value.is_reference && !value.is_pointer && (value.is_fixed_array || std::ranges::contains(program.structs, value.name, &struct_description::path));
    }

    std::optional<std::string> host_function_verifier::check_signature(const bytecode_program &program, const function_declaration &declaration, const function_signature &signature, std::vector<bytecode_type> first_registers) {
        function_signature expected = {.parameters = std::move(first_registers)};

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

    std::optional<std::string> host_function_verifier::find_error(const bytecode_program &program) {
        for (const auto &function : program.external_functions) {
            if (function.kind != external_function_kind::host) {
                continue;
            }

            if (const auto error = check_signature(program, function.declaration, function.signature)) {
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
                const auto &signature = program.functions[get_index(constructor.function)].signature;

                if (const auto error = check_signature(program, {.parameter_types = constructor.parameter_types}, signature, {bytecode_type::address})) {
                    return std::format("Constructor of \"{}\": {}", type.path, *error);
                }
            }
        }

        return std::nullopt;
    }
} // shade
