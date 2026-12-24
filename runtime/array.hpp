//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ARRAY_HPP
#define SHADE_ARRAY_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "host/array_bounds.hpp"
#include "host/null_reference.hpp"

namespace shade {
    template <typename type>
    struct host_type;

    /// A `T[]` of Shade. It does not own the elements, so the host must know that they still exist. See /docs/runtime/external-functions.md#types-of-part-4.
    template <typename type>
    class array {
        private:
            //the same layout as in Shade, see /docs/language/types/layout.md#layout

            type *p_address = nullptr;
            uint64_t p_length = 0;

            void check() const {
                if (p_address == nullptr) {
                    null_reference::fail();
                }
            }

        public:
            /// An array that is null.
            array() = default;

            array(std::nullptr_t) {
            }

            /// Refers to elements that are next to each other, which must exist as long as Shade uses the array.
            explicit array(type *const first, const size_t length) : p_address(first), p_length(first == nullptr ? 0 : length) {
            }

            /// A constant array with the same elements.
            template <typename other>
                requires (std::is_same_v<const other, type> && !std::is_same_v<other, type>)
            array(const array<other> &value) : p_address(value.get()), p_length(value ? value.get_length() : 0) {
            }

            explicit operator bool() const {
                return p_address != nullptr;
            }

            /// Throws a `runtime_error` if the array is null.
            [[nodiscard]] size_t get_length() const {
                check();

                return p_length;
            }

            /// Throws a `runtime_error` if the array is null, or if the index is out of bounds.
            type &operator[](const size_t index) const {
                array_bounds::check(p_address, p_length, index);

                return p_address[index];
            }

            /// Throws a `runtime_error` if the array is null.
            type *begin() const {
                check();

                return p_address;
            }

            /// Throws a `runtime_error` if the array is null.
            type *end() const {
                check();

                return p_address + p_length;
            }

            /// The address of the first element, which can be null.
            [[nodiscard]] type *get() const {
                return p_address;
            }
    };

    static_assert(sizeof(array<int32_t>) == 16, "An array takes 16 bytes in Shade.");
    static_assert(std::is_trivially_copyable_v<array<int32_t>>, "An array must be possible as a field of a registered struct.");
} // shade

#endif //SHADE_ARRAY_HPP
