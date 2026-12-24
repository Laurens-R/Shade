//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_OWNED_ARRAY_HPP
#define SHADE_OWNED_ARRAY_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "array.hpp"
#include "host/value_release.hpp"

namespace shade {
    class object_creator;

    /// An `owned T[]` of Shade. Its destructor releases the array with everything in it. See /docs/runtime/external-functions.md#types-of-part-4.
    template <typename type>
    class owned_array {
        private:
            //the same layout as in Shade, see /docs/language/types/layout.md#layout

            type *p_address = nullptr;
            uint64_t p_length = 0;

            /// Becomes the owner of an array of Shade.
            explicit owned_array(type *const address, const uint64_t length) : p_address(address), p_length(length) {
            }

            /// Makes this memory the owner of the array, without releasing it.
            void move_to(uint64_t *const memory) {
                memory[0] = reinterpret_cast<uint64_t>(std::exchange(p_address, nullptr));
                memory[1] = std::exchange(p_length, 0);
            }

            template <typename other>
            friend struct host_type;
            template <typename other>
            friend class owned_array;
            friend class object_creator;

        public:
            /// An array that is null.
            owned_array() = default;

            owned_array(std::nullptr_t) {
            }

            owned_array(owned_array &&other) noexcept : p_address(std::exchange(other.p_address, nullptr)), p_length(std::exchange(other.p_length, 0)) {
            }

            /// The same array, of which the elements can no longer be changed.
            template <typename other>
                requires (std::is_same_v<const other, type> && !std::is_same_v<other, type>)
            owned_array(owned_array<other> &&value) noexcept : p_address(std::exchange(value.p_address, nullptr)), p_length(std::exchange(value.p_length, 0)) {
            }

            owned_array(const owned_array &) = delete;
            owned_array &operator=(const owned_array &) = delete;

            owned_array &operator=(owned_array &&other) noexcept {
                //what a destructor in Shade stores here meanwhile goes to the temporary owner
                auto value = std::move(other);
                reset();
                std::swap(p_address, value.p_address);
                std::swap(p_length, value.p_length);

                return *this;
            }

            ~owned_array() {
                reset();
            }

            /// Releases the array now, so that it becomes null.
            void reset() noexcept {
                if (p_address != nullptr) {
                    //a destructor in Shade must not find the array that it belongs to
                    auto *const address = std::exchange(p_address, nullptr);
                    value_release::release_array(address, std::exchange(p_length, 0));
                }
            }

            explicit operator bool() const {
                return p_address != nullptr;
            }

            /// Throws a `runtime_error` if the array is null.
            [[nodiscard]] size_t get_length() const {
                return borrow().get_length();
            }

            /// Throws a `runtime_error` if the array is null, or if the index is out of bounds.
            type &operator[](const size_t index) const {
                return borrow()[index];
            }

            /// Throws a `runtime_error` if the array is null.
            type *begin() const {
                return borrow().begin();
            }

            /// Throws a `runtime_error` if the array is null.
            type *end() const {
                return borrow().end();
            }

            /// The address of the first element, which can be null.
            [[nodiscard]] type *get() const {
                return p_address;
            }

            /// The same array without an owner.
            [[nodiscard]] array<type> borrow() const {
                return array<type>(p_address, p_length);
            }
    };

    static_assert(sizeof(owned_array<int32_t>) == 16, "An owned array takes 16 bytes in Shade.");
} // shade

#endif //SHADE_OWNED_ARRAY_HPP
