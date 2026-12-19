//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "generic_scope.hpp"

#include <algorithm>
#include <iterator>

#include "function_definition.hpp"
#include "type_definition.hpp"

namespace shade {
    generic_scope generic_scope::create(const function_definition &function) {
        return {.type = function.related_type, .function = &function};
    }

    type_definition *generic_scope::find_parameter(const cstring &name) const {
        const auto find_in = [&name](const auto &owner) -> type_definition * {
            if (owner == nullptr) return nullptr;

            for (const auto &parameter : owner->generic_parameters) {
                if (parameter->name == name) return parameter.get();
            }
            return nullptr;
        };

        if (auto * const parameter = find_in(function != nullptr && !function->generic_arguments.empty() ? function->generic_function : function)) return parameter;
        return find_in(type != nullptr && type->generic_type != nullptr ? type->generic_type : type);
    }

    const type_expression *generic_scope::find_argument(const cstring &name) const {
        if (function != nullptr && !function->generic_arguments.empty()) {
            const auto &parameters = function->generic_function->generic_parameters;
            const auto found_parameter = std::ranges::find(parameters, name, [](const auto &parameter) { return parameter->name; });
            if (found_parameter != parameters.end()) {
                return &function->generic_arguments.at(std::ranges::distance(parameters.begin(), found_parameter));
            }
        }

        if (type == nullptr || type->generic_type == nullptr) {
            return nullptr;
        }

        const auto &names = type->generic_type->generics;
        const auto found_name = std::ranges::find(names, name);
        return found_name == names.end() ? nullptr : &type->generic_arguments.at(std::ranges::distance(names.begin(), found_name));
    }
} // shade
