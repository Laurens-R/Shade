//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "host_type_list.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/spelling.hpp>

#include "host_array_type.hpp"
#include "type_name.hpp"

namespace shade {
    void host_type_list::check_is_new(const std::string_view path, const std::type_index type) const {
        const auto is_same = [&](const auto &other) { return other.path == path || other.type == type; };

        if (std::ranges::any_of(p_structs, is_same) || std::ranges::any_of(p_enums, is_same)) {
            throw std::logic_error(std::format("runtime: the type `{}` is registered twice.", path));
        }
    }

    std::string_view host_type_list::find_path(const std::type_index type) const {
        const auto is_type = [&](const auto &other) { return other.type == type; };

        if (const auto result = std::ranges::find_if(p_structs, is_type); result != p_structs.end()) {
            return result->path;
        }

        const auto result = std::ranges::find_if(p_enums, is_type);

        return result == p_enums.end() ? std::string_view() : std::string_view(result->path);
    }

    size_t host_type_list::add_struct(host_struct type) {
        check_is_new(type.path, type.type);
        p_structs.push_back(std::move(type));

        return p_structs.size() - 1;
    }

    void host_type_list::add_field(const size_t struct_number, host_field field) {
        if (p_is_closed) {
            throw std::logic_error("runtime: `field` can only be used before `load`.");
        }

        auto &type = p_structs[struct_number];

        if (std::ranges::contains(type.fields, field.name, &host_field::name)) {
            throw std::logic_error(std::format("runtime: the field `{}` of `{}` is registered twice.", field.name, type.path));
        }

        type.fields.push_back(std::move(field));
    }

    void host_type_list::add_enum(host_enum type) {
        check_is_new(type.path, type.type);
        p_enums.push_back(std::move(type));
    }

    void host_type_list::close(const bytecode_program &program) {
        p_is_closed = true;

        for (auto &type : p_structs) {
            if (const auto result = std::ranges::find(program.structs, type.path, &struct_description::path); result != program.structs.end()) {
                type.program = *result;
            }
        }

        for (auto &type : p_enums) {
            if (const auto result = std::ranges::find(program.enums, type.path, &enum_description::path); result != program.enums.end()) {
                type.zero_value = result->zero_value;
            }
        }
    }

    const struct_description *host_type_list::find_struct(const std::type_index type) const {
        const auto result = std::ranges::find(p_structs, type, &host_struct::type);

        return result == p_structs.end() || !result->program ? nullptr : &*result->program;
    }

    std::optional<int64_t> host_type_list::find_enum_zero_value(const std::type_index type) const {
        const auto result = std::ranges::find(p_enums, type, &host_enum::type);

        return result == p_enums.end() ? std::nullopt : result->zero_value;
    }

    bool host_type_list::must_be_released(const host_type_description &type) const {
        //an array without an owner cannot have elements with one, so the outer one decides
        if (const auto part = std::ranges::find_if(type.parts, &host_array_part::is_dynamic); part != type.parts.end()) {
            return part->is_owned;
        }

        if (!type.is_value()) {
            return type.is_owned;
        }

        if (type.has_strings()) {
            return true;
        }

        const auto *const description = type.type ? find_struct(*type.type) : nullptr;

        return description != nullptr && description->step_count > 0;
    }

    bool host_type_list::has_correct_owner(const host_type_description &type) const {
        //the other types release themselves, or own nothing
        if (!type.is_released && (!type.is_value() || type.is_string())) {
            return true;
        }

        //a type that the program does not have gives another error
        if (type.is_value() && type.type && find_struct(*type.type) == nullptr) {
            return true;
        }

        return must_be_released(type) == type.is_released;
    }

    std::vector<std::string> host_type_list::describe_release_errors(const host_type_description &type) const {
        std::vector<std::string> errors;

        if (!has_correct_owner(type)) {
            const auto text = type.is_released ? "has nothing to release, so the host cannot use a `shade::value` for it" : "must be released, so the host must use a `shade::value` for it";
            errors.push_back(std::format("passes the type `{}`. It {}.", get_name(type), text));
        }

        for (const auto &passed_type : type.get_passed_types()) {
            errors.append_range(describe_release_errors(passed_type));
        }

        return errors;
    }

    bool host_type_list::is_released_correctly(const host_type_description &type) const {
        return describe_release_errors(type).empty();
    }

    std::vector<load_error> host_type_list::find_release_errors(const host_declaration &declaration) const {
        std::vector<load_error> errors;

        const auto check = [&](const host_type_description &type) {
            for (const auto &error : describe_release_errors(type)) {
                errors.push_back({.kind = load_error_kind::struct_is_different, .text = std::format("The function `{}` of the host {}", declaration.path, error), .path = declaration.path});
            }
        };

        std::ranges::for_each(declaration.parameters, check);

        if (declaration.result) {
            check(*declaration.result);
        }

        return errors;
    }

    std::string host_type_list::get_base_name(const host_type_description &type) const {
        if (type.is_function) {
            std::string parameters;

            for (const auto &parameter : type.function_parameters) {
                if (!parameters.empty()) {
                    parameters += std::format("{} ", spelling::functions::func_argument_separator);
                }

                parameters += get_name(parameter);
            }

            const auto result = type.function_results.empty() ? "" : std::format(" {} {}", spelling::functions::func_return_type, get_name(type.function_results.front()));

            return std::format("{}{}{}{}{}", spelling::functions::keyword_func, spelling::functions::begin_arguments, parameters, spelling::functions::end_arguments, result);
        }

        if (type.type) {
            const auto path = find_path(*type.type);

            return path.empty() ? get_type_name(*type.type) : std::string(path);
        }

        return std::string(type.name);
    }

    std::string host_type_list::get_name(const host_type_description &type) const {
        const auto get_part_name = [](const host_array_part &part) { return part.is_dynamic ? std::string(spelling::types::dynamic_array) : std::format("{}{}{}", spelling::types::array_index_begin, part.length, spelling::types::array_index_end); };
        std::string name;
        const auto add_modifier = [&name](const bool is_present, const std::string_view modifier) {
            if (is_present) {
                name += std::format("{} ", modifier);
            }
        };

        const bool has_owned_array = std::ranges::any_of(type.parts, &host_array_part::is_owned);
        const bool has_borrowed_array = std::ranges::any_of(type.parts, [](const host_array_part &part) { return part.is_dynamic && !part.is_owned; });

        //the owner of the outer array does not own the arrays in it
        if (has_owned_array && has_borrowed_array) {
            add_modifier(type.parts.front().is_owned, spelling::types::keyword_owning);

            return std::format("{}{}{}{}{}", name, spelling::groups::begin_group, get_name(host_array_type::get_element_type(type)), spelling::groups::end_group, get_part_name(type.parts.front()));
        }

        //the array owns its elements, but not what they refer to
        const bool is_owner_separate = has_owned_array && !type.is_owned && (type.is_ref || type.pointer_count > 0);
        //without it, the brackets would belong to the return type
        const bool has_group = is_owner_separate || (!type.parts.empty() && !type.function_results.empty());

        if (is_owner_separate) {
            add_modifier(true, spelling::types::keyword_owning);
            add_modifier(type.is_const, spelling::types::keyword_constant);
        }

        if (has_group) {
            name += spelling::groups::begin_group;
        }

        add_modifier(!is_owner_separate && (type.is_owned || has_owned_array), spelling::types::keyword_owning);
        add_modifier((!is_owner_separate && type.is_const) || type.has_constant_elements, spelling::types::keyword_constant);
        add_modifier(type.is_ref, spelling::types::keyword_reference);

        for (size_t index = 0; index < type.pointer_count; ++index) {
            add_modifier(true, spelling::types::keyword_pointer);
        }

        name += get_base_name(type);

        if (has_group) {
            name += spelling::groups::end_group;
        }

        for (const auto &part : type.parts) {
            name += get_part_name(part);
        }

        return name;
    }

    std::string host_type_list::get_function_type_name(const host_type_description &type) const {
        return get_base_name(type);
    }

    function_declaration host_type_list::create_declaration(const host_declaration &declaration) const {
        function_declaration result{.path = declaration.path};

        for (const auto &parameter : declaration.parameters) {
            result.parameter_types.push_back(get_name(parameter));
        }

        if (declaration.result) {
            result.return_type = get_name(*declaration.result);
        }

        return result;
    }

    void host_type_list::add_missing_types(const host_type_description &type, std::vector<std::type_index> &missing) const {
        if (type.type && find_path(*type.type).empty() && !std::ranges::contains(missing, *type.type)) {
            missing.push_back(*type.type);
        }

        for (const auto &passed_type : type.get_passed_types()) {
            add_missing_types(passed_type, missing);
        }
    }

    std::vector<std::type_index> host_type_list::find_missing_types(const host_type_description &type) const {
        std::vector<std::type_index> missing;
        add_missing_types(type, missing);

        return missing;
    }

    std::vector<std::type_index> host_type_list::find_missing_types(const host_declaration &declaration) const {
        std::vector<std::type_index> missing;

        for (const auto &type : declaration.parameters) {
            add_missing_types(type, missing);
        }

        if (declaration.result) {
            add_missing_types(*declaration.result, missing);
        }

        return missing;
    }

    void host_type_list::compare_struct(const host_struct &host, const struct_description &program, std::vector<load_error> &errors) const {
        const auto add_error = [&](const load_error_kind kind, std::string text) {
            errors.push_back({.kind = kind, .text = std::move(text), .path = host.path});
        };

        if (host.size != program.size) {
            add_error(load_error_kind::struct_is_different, std::format("The struct `{}` has a size of {} in the host, and of {} in the program.", host.path, host.size, program.size));
        }

        if (host.alignment != program.alignment) {
            add_error(load_error_kind::struct_is_different, std::format("The struct `{}` has an alignment of {} in the host, and of {} in the program.", host.path, host.alignment, program.alignment));
        }

        for (const auto &field : program.fields) {
            const auto result = std::ranges::find(host.fields, field.name, &host_field::name);

            if (result == host.fields.end()) {
                add_error(load_error_kind::struct_is_different, std::format("The host has not registered the field `{}` of the struct `{}`.", field.name, host.path));
                continue;
            }

            if (const auto missing = find_missing_types(result->type); !missing.empty()) {
                for (const auto type : missing) {
                    add_error(load_error_kind::type_is_not_registered, std::format("The field `{}` of the struct `{}` {} the C++ type `{}`, which is not registered.", field.name, host.path, result->type.is_function ? "uses" : "has", get_type_name(type)));
                }
            } else if (const auto type = get_name(result->type); type != field.type) {
                add_error(load_error_kind::struct_is_different, std::format("The field `{}` of the struct `{}` has the type `{}` in the host, and `{}` in the program.", field.name, host.path, type, field.type));
            }

            //Shade releases a field itself, but the host calls a function value in it
            for (const auto &passed_type : result->type.get_passed_types()) {
                for (const auto &error : describe_release_errors(passed_type)) {
                    add_error(load_error_kind::struct_is_different, std::format("The field `{}` of the struct `{}` {}", field.name, host.path, error));
                }
            }

            if (result->offset != field.offset) {
                add_error(load_error_kind::struct_is_different, std::format("The field `{}` of the struct `{}` is at offset {} in the host, and at {} in the program.", field.name, host.path, result->offset, field.offset));
            }
        }

        for (const auto &field : host.fields) {
            if (!std::ranges::contains(program.fields, field.name, &field_description::name)) {
                add_error(load_error_kind::struct_is_different, std::format("The struct `{}` has no field `{}` in the program.", host.path, field.name));
            }
        }
    }

    std::vector<load_error> host_type_list::find_errors(const bytecode_program &program) const {
        std::vector<load_error> errors;

        for (const auto &type : p_structs) {
            const auto result = std::ranges::find(program.structs, type.path, &struct_description::path);

            if (result != program.structs.end()) {
                compare_struct(type, *result, errors);
            } else if (!type.is_optional) {
                errors.push_back({.kind = load_error_kind::type_is_unknown, .text = std::format("The program has no struct `{}`.", type.path), .path = type.path});
            }
        }

        for (const auto &type : p_enums) {
            const auto result = std::ranges::find(program.enums, type.path, &enum_description::path);

            if (result == program.enums.end()) {
                if (!type.is_optional) {
                    errors.push_back({.kind = load_error_kind::type_is_unknown, .text = std::format("The program has no enum `{}`.", type.path), .path = type.path});
                }
            } else if (const auto integer_type = get_name(type.integer_type); integer_type != result->integer_type) {
                errors.push_back({.kind = load_error_kind::enum_is_different, .text = std::format("The enum `{}` has the integer type `{}` in the host, and `{}` in the program.", type.path, integer_type, result->integer_type), .path = type.path});
            }
        }

        return errors;
    }
} // shade
