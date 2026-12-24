//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_HPP
#define SHADE_REFERENCE_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "host/null_reference.hpp"

namespace shade {
    /// A `ref` of Shade. It does not own anything, so the host must know that the object still exists. See /docs/runtime/external-functions.md#types-of-part-3.
    template <typename type>
    class reference {
        private:
            //the same layout as in Shade, see /docs/language/types/layout.md#layout

            type *p_address = nullptr;
            uint64_t p_size = 0;

            void check() const {
                if (p_address == nullptr) {
                    null_reference::fail();
                }
            }

        public:
            /// A reference that is null.
            reference() = default;

            reference(std::nullptr_t) {
            }

            /// Refers to the object, which must exist as long as Shade uses the reference.
            reference(type &object) : p_address(&object), p_size(sizeof(type)) {
            }

            /// A constant reference to the same object.
            template <typename other>
                requires (std::is_same_v<const other, type> && !std::is_same_v<other, type>)
            reference(const reference<other> &value) : p_address(value.get()), p_size(value ? sizeof(type) : 0) {
            }

            explicit operator bool() const {
                return p_address != nullptr;
            }

            /// Throws a `runtime_error` if the reference is null.
            type &operator*() const {
                check();

                return *p_address;
            }

            /// Throws a `runtime_error` if the reference is null.
            type *operator->() const {
                check();

                return p_address;
            }

            /// The address, which can be null.
            [[nodiscard]] type *get() const {
                return p_address;
            }

            /// Whether both refer to the same object.
            bool operator==(const reference &other) const {
                return p_address == other.p_address;
            }
    };

    static_assert(sizeof(reference<int32_t>) == 16, "A reference takes 16 bytes in Shade.");
    static_assert(std::is_trivially_copyable_v<reference<int32_t>>, "A reference must be possible as a field of a registered struct.");
} // shade

#endif //SHADE_REFERENCE_HPP
