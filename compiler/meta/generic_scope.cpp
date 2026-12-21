//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "generic_scope.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <vector>

#include "function_definition.hpp"
#include "type_definition.hpp"
#include "type_expression.hpp"

namespace shade {
    namespace {
        /// The argument at the position of the parameter with the given name. Returns nullptr if there is no such parameter.
        const type_expression *find_argument_of(const auto &parameters, const std::vector<type_expression> &arguments, const cstring &name, const auto &get_name) {
            const auto found_parameter = std::ranges::find(parameters, name, get_name);
            return found_parameter == parameters.end() ? nullptr : &arguments.at(std::ranges::distance(parameters.begin(), found_parameter));
        }
    }

    generic_scope generic_scope::create(const function_definition &function) {
        return {.type = function.related_type, .function = &function};
    }

    type_definition *generic_scope::find_parameter(const cstring &name) const {
        const auto find_in = [&name](const auto &owner) -> type_definition * {
            if (owner == nullptr) {
                return nullptr;
            }

            for (const auto &parameter : owner->generic_parameters) {
                if (parameter->name == name) {
                    return parameter.get();
                }
            }

            return nullptr;
        };

        if (auto *const parameter = find_in(function != nullptr && !function->generic_arguments.empty() ? function->generic_function : function)) {
            return parameter;
        }

        if (auto *const parameter = find_in(type != nullptr && type->generic_type != nullptr ? type->generic_type : type)) {
            return parameter;
        }

        const auto *const surrounding_function = function != nullptr ? function->get_surrounding_function() : nullptr;

        return surrounding_function != nullptr ? create(*surrounding_function).find_parameter(name) : nullptr;
    }

    const type_expression *generic_scope::find_argument(const cstring &name) const {
        if (function != nullptr && !function->generic_arguments.empty()) {
            const auto &parameters = function->generic_function->generic_parameters;
            const auto get_name = [](const auto &parameter) {
                return parameter->name;
            };

            if (const auto *const argument = find_argument_of(parameters, function->generic_arguments, name, get_name)) {
                return argument;
            }
        }

        if (const auto *const surrounding_function = function != nullptr ? function->get_surrounding_function() : nullptr) {
            return create(*surrounding_function).find_argument(name);
        }

        if (type == nullptr || type->generic_type == nullptr) {
            return nullptr;
        }

        return find_argument_of(type->generic_type->generics, type->generic_arguments, name, std::identity{});
    }
} // shade
