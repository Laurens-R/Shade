//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_type.hpp"

#include <format>

#include "../lang/spelling.hpp"

namespace shade {
    simd_type::simd_type(const size_t size, const primitive_types element) : p_size(size), p_element(element) {
    }

    std::optional<simd_type> simd_type::find(const type_definition &definition) {
        //the original type of an alias is never an alias itself
        if (definition.original_type) {
            return definition.original_type->is_array() ? std::nullopt : find(*definition.original_type->type);
        }

        if (definition.primitive_type != primitive_types::simd || definition.generic_type == nullptr) {
            return std::nullopt;
        }

        return simd_type(get_size(definition), definition.generic_arguments.front().type->primitive_type);
    }

    size_t simd_type::get_size(const type_definition &definition) {
        const auto &generic_type = definition.generic_type != nullptr ? *definition.generic_type : definition;
        return generic_type.name == spelling::types::simd_256 ? p_size_of_256_bits : p_size_of_128_bits;
    }

    size_t simd_type::get_size() const {
        return p_size;
    }

    primitive_types simd_type::get_element() const {
        return p_element;
    }

    size_t simd_type::get_element_count() const {
        return p_size / type_definition::get_for_primitive_type(p_element).get_size();
    }

    cstring simd_type::get_path() const {
        const auto name = p_size == p_size_of_256_bits ? spelling::types::simd_256 : spelling::types::simd_128;
        return cstring(std::format("{}{}{}{}", name, spelling::generics::generic_begin, type_definition::get_for_primitive_type(p_element).name.to_std_string_view(), spelling::generics::generic_end));
    }
} // shade
