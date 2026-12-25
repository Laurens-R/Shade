//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_FUNCTION_CREATOR_HPP
#define SHADE_FUNCTION_CREATOR_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>

#include <shared/limits.hpp>

#include "../function.hpp"
#include "../owned_function.hpp"
#include "host_function_object.hpp"
#include "host_invocation.hpp"
#include "host_type.hpp"
#include "host_type_description.hpp"

namespace shade {
    class runtime;

    /// Makes a function value out of a lambda or function object of C++. See /docs/runtime/external-functions.md#creating-a-function.
    class function_creator {
        private:
            runtime &p_owner;

            template <typename type>
            struct function_parts;

            template <typename result, typename... parameters>
            struct function_parts<result(parameters...)> {
                /// Whether the callable gets the runtime before the other arguments.
                template <typename callable_type>
                static constexpr bool receives_runtime = std::is_invocable_r_v<result, callable_type &, runtime &, parameters...>;

                template <typename callable_type>
                static constexpr bool can_call = receives_runtime<callable_type> || std::is_invocable_r_v<result, callable_type &, parameters...>;

                template <typename callable_type>
                static constexpr bool returns_new_value = [] {
                    if constexpr (receives_runtime<callable_type>) {
                        return refers_to_new_value<result, std::invoke_result_t<callable_type &, runtime &, parameters...>>;
                    } else if constexpr (can_call<callable_type>) {
                        return refers_to_new_value<result, std::invoke_result_t<callable_type &, parameters...>>;
                    } else {
                        return false;
                    }
                }();

                template <typename callable_type>
                static void call(runtime &owner, void *const callable, const uint64_t *const arguments, uint64_t *const result_memory) {
                    host_invocation<receives_runtime<callable_type>, result, parameters...>::run(owner, *static_cast<callable_type *>(callable), arguments, result_memory);
                }
            };

            template <typename callable_type>
            static void destroy(void *const callable) {
                std::destroy_at(static_cast<callable_type *>(callable));
            }

            /// The address for a type that has been used before. Building the text of the type each time would take longer than everything else.
            [[nodiscard]] std::optional<uint64_t> find_call_address(std::type_index type) const;
            /// Finds the function for the type in the program. Throws a `std::logic_error` if there is none.
            [[nodiscard]] uint64_t add_call_address(std::type_index type, const host_type_description &description) const;

            template <typename type>
            [[nodiscard]] uint64_t get_call_address() const {
                const auto address = find_call_address(typeid(type));

                return address ? *address : add_call_address(typeid(type), host_type<function<type>>::describe());
            }

            /// The memory for an object with a callable of this size. Throws a `runtime_error` if there is none left.
            [[nodiscard]] host_function_object *allocate(size_t callable_size) const;
            /// Gives back the memory of an object without a callable.
            void free(host_function_object *object) const noexcept;
            /// From here on, Shade can release the object, and the end of the program destroys it.
            void add(host_function_object *object, host_function_object::call_function call, host_function_object::destroy_function destroy) const;

        public:
            explicit function_creator(runtime &owner);

            template <typename type, typename callable_type>
            [[nodiscard]] owned_function<type> create(callable_type callable) const {
                static_assert(host_type<function<type>>::exists, "The function type does not exist in Shade. Its parameters and result must be types such as int32_t, double, shade::reference, shade::function, a struct that is trivially copyable, or a shade::value for a struct or std::array that must be released.");
                using parts = function_parts<type>;
                static_assert(parts::template can_call<callable_type>, "The callable cannot be called with the parameters of the function type, or its result does not fit.");
                static_assert(!parts::template returns_new_value<callable_type>, "A callable that returns a new value cannot be used where the result is a shade::reference, because that value no longer exists after the call. Return a reference to an object that still exists.");
                static_assert(alignof(callable_type) <= limits::maximum_alignment, "The alignment of the callable is too large: a block of Shade has an alignment of 8.");

                const auto call_address = get_call_address<type>();
                auto *const object = allocate(sizeof(callable_type));

                try {
                    new (object->get_callable()) callable_type(std::move(callable));
                } catch (...) {
                    free(object);
                    throw;
                }

                add(object, &parts::template call<callable_type>, &destroy<callable_type>);

                return owned_function<type>(call_address, reinterpret_cast<uint64_t>(object));
            }
    };
} // shade

#endif //SHADE_FUNCTION_CREATOR_HPP
