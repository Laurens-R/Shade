//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "host_function_verifier.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <utility>

#include "callable_function.hpp"
#include "constructor_description.hpp"
#include "enum_description.hpp"
#include "external_function.hpp"
#include "field_description.hpp"
#include "function_type_description.hpp"
#include "struct_description.hpp"

namespace shade {
    namespace {
        constexpr std::array<std::pair<std::string_view, bytecode_type>, 12> number_types = {{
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
            {"bool", bytecode_type::boolean},
            {"char", bytecode_type::i32}
        }};

        /// What the name of a type says about the value itself, without what an address refers to.
        struct value_type {
            std::string_view name;
            bool is_reference = false;
            bool is_pointer = false;
            bool is_fixed_array = false;
            bool is_function = false;
        };

        bool remove_modifier(std::string_view &type, const std::string_view modifier) {
            if (!type.starts_with(modifier)) {
                return false;
            }

            type.remove_prefix(modifier.size());

            return true;
        }

        /// The types in the name of a function type, such as `func(i32) -> i32`. Empty if it is another type.
        std::optional<function_declaration> split_function_type(std::string_view type) {
            if (!remove_modifier(type, "func(")) {
                return std::nullopt;
            }

            constexpr std::string_view separator = ", ";
            function_declaration types;
            size_t start = 0;
            size_t depth = 0;

            for (size_t index = 0; index < type.size(); ++index) {
                const char character = type[index];

                if (character == '-') {
                    //the `>` of an arrow does not end generic arguments
                    ++index;
                } else if (character == '(' || character == '<') {
                    ++depth;
                } else if (depth > 0) {
                    depth -= character == ')' || character == '>' ? 1 : 0;
                } else if (character == ',' || character == ')') {
                    if (index > start) {
                        types.parameter_types.emplace_back(type.substr(start, index - start));
                    }

                    if (character == ',') {
                        start = index + separator.size();
                        continue;
                    }

                    type.remove_prefix(index + 1);

                    //brackets after a return type belong to that type
                    if (remove_modifier(type, " -> ")) {
                        types.return_type = type;
                    }

                    return type.empty() == types.return_type.empty() ? std::optional(types) : std::nullopt;
                }
            }

            return std::nullopt;
        }

        /// Whether the name is that of a function value, and not of an array of them.
        bool is_function(std::string_view type) {
            remove_modifier(type, "owned ");
            remove_modifier(type, "const ");

            return remove_modifier(type, "ref ") && split_function_type(type);
        }

        value_type get_value_type(std::string_view type) {
            if (is_function(type)) {
                return {.name = type, .is_function = true};
            }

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

        if (value.is_function) {
            return std::vector{bytecode_type::address, bytecode_type::address};
        }

        if (value.is_reference || (value.name == "string" && !value.is_pointer && !value.is_fixed_array)) {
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
        const auto is_used_in = [](const std::string &type) { return type.contains("func("); };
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
                const auto &signature = program.functions[get_index(constructor.function)].signature;

                if (const auto error = check_signature(program, {.parameter_types = constructor.parameter_types}, signature, {bytecode_type::address})) {
                    return std::format("Constructor of \"{}\": {}", type.path, *error);
                }
            }
        }

        for (const auto &[name, number] : program.function_types) {
            const auto types = split_function_type(name);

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
