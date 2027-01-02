//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "host_function_list.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include <shared/spelling.hpp>

#include "type_name.hpp"

namespace shade {
    namespace {
        std::string describe_return_type(const function_declaration &declaration) {
            return declaration.return_type.empty() ? "nothing" : std::format("`{}`", declaration.return_type);
        }
    }

    std::string host_function_list::describe_missing_function(const function_declaration &declaration) const {
        std::string others;

        for (const auto &function : p_functions) {
            if (function.declaration.path == declaration.path) {
                others += std::format("{}`{}`", others.empty() ? "" : ", ", function.declaration.get_text());
            }
        }

        const auto text = std::format("The host has not registered `{}`.", declaration.get_text());

        return others.empty() ? text : std::format("{} It has {}.", text, others);
    }

    bool host_function_list::has_incomplete_function(const std::string_view path) const {
        return std::ranges::any_of(p_functions, [&](const host_function &function) { return !function.is_complete && function.types.path == path; });
    }

    void host_function_list::add(host_function function, const host_type_list &types) {
        if (std::ranges::any_of(p_functions, [&](const host_function &other) { return other.types.is_same_function(function.types); })) {
            throw std::logic_error(std::format("runtime: the function `{}` is registered twice.", types.create_declaration(function.types).get_text()));
        }

        p_functions.push_back(std::move(function));
    }

    std::vector<load_error> host_function_list::complete(const host_type_list &types) {
        std::vector<load_error> errors;

        for (auto &function : p_functions) {
            function.declaration = types.create_declaration(function.types);
            const auto missing = types.find_missing_types(function.types);
            function.is_complete = missing.empty();

            for (const auto type : missing) {
                errors.push_back({.kind = load_error_kind::type_is_not_registered, .text = std::format("The function `{}` of the host uses the C++ type `{}`, which is not registered.", function.declaration.path, get_type_name(type)), .path = function.declaration.path});
            }
        }

        return errors;
    }

    const host_function *host_function_list::find(const function_declaration &declaration) const {
        const auto result = std::ranges::find_if(p_functions, [&](const host_function &function) {
            return function.declaration.is_same_function(declaration);
        });

        return result == p_functions.end() ? nullptr : &*result;
    }

    std::vector<load_error> host_function_list::find_errors(const bytecode_program &program, const host_type_list &types) const {
        std::vector<load_error> errors;
        std::vector<const function_declaration *> checked;

        for (const auto &external : program.external_functions) {
            if (external.kind != external_function_kind::host) {
                continue;
            }

            const auto &declaration = external.declaration;
            const auto same_count = std::ranges::count_if(checked, [&](const function_declaration *other) { return other->is_same_function(declaration); });
            checked.push_back(&declaration);

            if (same_count > 0) {
                //the other differences have been reported for the first one
                if (same_count == 1) {
                    errors.push_back({.kind = load_error_kind::function_is_ambiguous, .text = std::format("The program has more than one function `{}` with `{}{}`. They only differ in a `{}` that C++ does not have.", declaration.get_text(), spelling::attributes::attr_indicator, spelling::attributes::external_host, spelling::types::keyword_constant), .path = declaration.path});
                }

                continue;
            }

            const auto *const function = find(declaration);

            if (function == nullptr) {
                if (has_incomplete_function(declaration.path)) {
                    continue;
                }

                errors.push_back({.kind = load_error_kind::function_is_missing, .text = describe_missing_function(declaration), .path = declaration.path});
            } else if (function->declaration.return_type != declaration.return_type) {
                errors.push_back({.kind = load_error_kind::wrong_return_type, .text = std::format("The function `{}` of the host returns {}, and the program expects {}.", declaration.get_text(), describe_return_type(function->declaration), describe_return_type(declaration)), .path = declaration.path});
            }
        }

        for (const auto &function : p_functions) {
            errors.append_range(types.find_release_errors(function.types));
            const bool is_used = std::ranges::any_of(program.external_functions, [&](const external_function &external) {
                return external.kind == external_function_kind::host && external.declaration.is_same_function(function.declaration);
            });

            if (!is_used && !function.is_optional && function.is_complete) {
                errors.push_back({.kind = load_error_kind::function_is_unknown, .text = std::format("The program does not declare `{}` with `{}{}`.", function.declaration.get_text(), spelling::attributes::attr_indicator, spelling::attributes::external_host), .path = function.declaration.path});
            }
        }

        return errors;
    }
} // shade
