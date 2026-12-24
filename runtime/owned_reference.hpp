//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_OWNED_REFERENCE_HPP
#define SHADE_OWNED_REFERENCE_HPP

#include <cstddef>
#include <cstdint>
#include <utility>

#include "host/value_release.hpp"
#include "reference.hpp"

namespace shade {
    class object_creator;

    /// An `owned ref` of Shade. Its destructor releases the object, and also runs a destructor that is written in Shade. See /docs/runtime/external-functions.md#types-of-part-4.
    template <typename type>
    class owned_reference {
        private:
            //the same layout as in Shade, see /docs/language/types/layout.md#layout

            type *p_address = nullptr;
            uint64_t p_size = 0;

            /// Becomes the owner of an object of Shade.
            explicit owned_reference(type *const address, const uint64_t size) : p_address(address), p_size(size) {
            }

            /// Makes this memory the owner of the object, without releasing it.
            void move_to(uint64_t *const memory) {
                memory[0] = reinterpret_cast<uint64_t>(std::exchange(p_address, nullptr));
                memory[1] = std::exchange(p_size, 0);
            }

            template <typename other>
            friend struct host_type;
            friend class object_creator;

        public:
            /// A reference that is null.
            owned_reference() = default;

            owned_reference(std::nullptr_t) {
            }

            owned_reference(owned_reference &&other) noexcept : p_address(std::exchange(other.p_address, nullptr)), p_size(std::exchange(other.p_size, 0)) {
            }

            owned_reference(const owned_reference &) = delete;
            owned_reference &operator=(const owned_reference &) = delete;

            owned_reference &operator=(owned_reference &&other) noexcept {
                //what a destructor in Shade stores here meanwhile goes to the temporary owner
                auto value = std::move(other);
                reset();
                std::swap(p_address, value.p_address);
                std::swap(p_size, value.p_size);

                return *this;
            }

            ~owned_reference() {
                reset();
            }

            /// Releases the object now, so that the reference becomes null.
            void reset() noexcept {
                if (p_address != nullptr) {
                    //a destructor in Shade must not find the object that it belongs to
                    auto *const address = std::exchange(p_address, nullptr);
                    p_size = 0;
                    value_release::release_object(address);
                }
            }

            explicit operator bool() const {
                return p_address != nullptr;
            }

            /// Throws a `runtime_error` if the reference is null.
            type &operator*() const {
                return *borrow();
            }

            /// Throws a `runtime_error` if the reference is null.
            type *operator->() const {
                return borrow().operator->();
            }

            /// The address, which can be null.
            [[nodiscard]] type *get() const {
                return p_address;
            }

            /// A reference to the same object that does not own it.
            [[nodiscard]] reference<type> borrow() const {
                return p_address == nullptr ? reference<type>() : reference<type>(*p_address);
            }
    };

    static_assert(sizeof(owned_reference<int32_t>) == 16, "An owned reference takes 16 bytes in Shade.");
} // shade

#endif //SHADE_OWNED_REFERENCE_HPP
