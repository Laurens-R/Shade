//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "declaration_text.hpp"

#include <format>
#include <string_view>
#include <type_traits>
#include <variant>

#include <compiler/frontend/meta/constant_evaluator.hpp>
#include <compiler/frontend/meta/function_kind.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

namespace shade {
    namespace {
        /// The type can be unknown after an error.
        std::string get_type_text(const type_expression &type) {
            return type.is_void() || !type.is_valid ? std::string(spelling::variables::keyword_auto_type) : type.get_name().to_std_string();
        }

        std::string get_private_text(const bool is_private) {
            return is_private ? std::string(spelling::visibility::keyword_private) + " " : "";
        }

        std::string join(const auto &items, const auto &get_text) {
            std::string text;

            for (const auto &item : items) {
                if (!text.empty()) {
                    text += std::format("{} ", spelling::groups::group_separator_arguments);
                }

                text += get_text(item);
            }

            return text;
        }

        std::string get_generics_text(const auto &names, const auto &get_name) {
            return names.empty() ? "" : std::format("{}{}{}", spelling::generics::generic_begin, join(names, get_name), spelling::generics::generic_end);
        }

        std::string get_text(const module_definition &module) {
            return std::format("{}{} {}", get_private_text(module.is_private), spelling::modules::keyword_module, module.full_path.to_std_string_view());
        }

        std::string get_text(const type_definition &type) {
            if (type.is_primitive) {
                return type.full_path.to_std_string();
            }

            if (type.is_enum) {
                const auto integer_type = type.enum_type == primitive_types::i32 ? "" : type_definition::get_for_primitive_type(type.enum_type).name.to_std_string() + " ";

                return std::format("{}{} {}{}", get_private_text(type.is_private), spelling::enums::keyword_enum, integer_type, type.full_path.to_std_string_view());
            }

            const auto generics = get_generics_text(type.generics, [](const cstring &name) { return name.to_std_string(); });

            return std::format("{}{} {}{}", get_private_text(type.is_private), spelling::structs::keyword_struct, type.full_path.to_std_string_view(), generics);
        }

        std::string get_text(const function_definition &function) {
            const auto generics = get_generics_text(function.generic_parameters, [](const auto &parameter) { return parameter->name.to_std_string(); });
            const auto parameters = join(declaration_text::get_parameters(function), [](const std::string &parameter) { return parameter; });
            const auto return_type = function.has_return_type ? std::format(" {} {}", spelling::functions::func_return_type, get_type_text(function.return_type)) : "";
            //the path of a constructor already ends with its keyword
            const auto keyword = function.kind == function_kind::function ? std::string(spelling::functions::keyword_func) + " " : "";

            return std::format("{}{}{}{}({}){}", get_private_text(function.is_private), keyword, function.full_path.to_std_string_view(), generics, parameters, return_type);
        }

        std::string get_text(const variable_definition &variable) {
            return std::format("{}{} {}", get_private_text(variable.is_private), get_type_text(variable.type_declaration), variable.name.to_std_string_view());
        }

        std::string get_text(const function_argument &argument) {
            //the value itself is only in the AST
            const auto default_value = argument.default_value != nullptr ? std::format(" {} ...", spelling::variables::assignment) : "";

            return std::format("{} {}{}", get_type_text(argument.type), argument.name.to_std_string_view(), default_value);
        }

        std::string get_text(const found_enum_entry &found) {
            return std::format("{}{}{} = {}", found.type->full_path.to_std_string_view(), spelling::modules::module_separator, found.entry->name.to_std_string_view(), constant_evaluator::get_text(found.entry->value, found.type->enum_type).to_std_string_view());
        }
    }

    std::string declaration_text::get(const found_definition &definition) {
        return std::visit([]<typename definition_type>(const definition_type &found) {
            if constexpr (std::is_pointer_v<definition_type>) {
                return get_text(*found);
            } else {
                return get_text(found);
            }
        }, definition);
    }

    std::vector<std::string> declaration_text::get_parameters(const function_definition &function) {
        std::vector<std::string> parameters;

        for (const auto &argument : function.arguments) {
            parameters.push_back(get_text(argument));
        }

        if (function.has_variable_arguments) {
            parameters.emplace_back(spelling::functions::variable_arguments);
        }

        return parameters;
    }
} // shade
