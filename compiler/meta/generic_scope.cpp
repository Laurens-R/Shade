//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "generic_scope.hpp"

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

        if (auto * const parameter = find_in(function)) return parameter;
        return find_in(type);
    }
} // shade
