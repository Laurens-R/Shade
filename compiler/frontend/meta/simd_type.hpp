//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_TYPE_HPP
#define SHADE_SIMD_TYPE_HPP

#include <cstddef>
#include <optional>

#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

#include "type_definition.hpp"

namespace shade {
    /// What a SIMD type consists of, such as 16 bytes with elements of the type `f32`. See /docs/compiler/parser/simd.md#types.
    class simd_type final {
        private:
            static constexpr size_t p_size_of_128_bits = 16;
            static constexpr size_t p_size_of_256_bits = 32;

            size_t p_size;
            primitive_types p_element;

        public:
            /// That of both sizes, see /docs/language/types/layout.md.
            static constexpr size_t alignment = limits::maximum_alignment;

            simd_type(size_t size, primitive_types element);

            /// Empty if the definition is another type, or a generic one such as `simd128<T>`. For an alias, this is its original type.
            static std::optional<simd_type> find(const type_definition &definition);

            /// The size of a SIMD type in bytes, which is also known if the elements are not.
            static size_t get_size(const type_definition &definition);

            [[nodiscard]] size_t get_size() const;

            [[nodiscard]] primitive_types get_element() const;

            [[nodiscard]] size_t get_element_count() const;

            /// The full path of the definition, such as `simd128<f32>`.
            [[nodiscard]] cstring get_path() const;
    };
} // shade

#endif //SHADE_SIMD_TYPE_HPP
