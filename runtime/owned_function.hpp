//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_OWNED_FUNCTION_HPP
#define SHADE_OWNED_FUNCTION_HPP

#include <cstddef>
#include <cstdint>
#include <utility>

#include "function.hpp"
#include "host/value_release.hpp"

namespace shade {
    template <typename type>
    class owned_function;
    class function_creator;

    /// An `owned ref func` of Shade. Its destructor releases the lambda with everything that it has captured. See /docs/runtime/external-functions.md#types-of-part-6.
    template <typename result, typename... parameters>
    class owned_function<result(parameters...)> {
        private:
            //the same layout as in Shade, see /docs/compiler/function-values.md#the-value

            uint64_t p_call_address = 0;
            uint64_t p_object_address = 0;

            /// Becomes the owner of an object of Shade.
            explicit owned_function(const uint64_t call_address, const uint64_t object_address) : p_call_address(call_address), p_object_address(object_address) {
            }

            /// Makes this memory the owner of the object, without releasing it.
            void move_to(uint64_t *const memory) {
                memory[0] = std::exchange(p_call_address, 0);
                memory[1] = std::exchange(p_object_address, 0);
            }

            template <typename other>
            friend struct host_type;
            friend class function_creator;

        public:
            /// A function that is null.
            owned_function() = default;

            owned_function(std::nullptr_t) {
            }

            owned_function(owned_function &&other) noexcept : p_call_address(std::exchange(other.p_call_address, 0)), p_object_address(std::exchange(other.p_object_address, 0)) {
            }

            owned_function(const owned_function &) = delete;
            owned_function &operator=(const owned_function &) = delete;

            owned_function &operator=(owned_function &&other) noexcept {
                //what the release stores here meanwhile goes to the temporary owner
                auto value = std::move(other);
                reset();
                std::swap(p_call_address, value.p_call_address);
                std::swap(p_object_address, value.p_object_address);

                return *this;
            }

            ~owned_function() {
                reset();
            }

            /// Releases the object now, so that the function becomes null.
            void reset() noexcept {
                p_call_address = 0;

                if (p_object_address != 0) {
                    value_release::release_function(std::exchange(p_object_address, 0));
                }
            }

            explicit operator bool() const {
                return p_call_address != 0;
            }

            /// Throws the same as `shade::function`.
            result operator()(parameters... values) const {
                return borrow()(std::move(values)...);
            }

            /// The same function without an owner.
            [[nodiscard]] function<result(parameters...)> borrow() const {
                return function<result(parameters...)>(p_call_address, p_object_address);
            }
    };

    static_assert(sizeof(owned_function<void()>) == 16, "An owned function value takes 16 bytes in Shade.");
} // shade

#endif //SHADE_OWNED_FUNCTION_HPP
