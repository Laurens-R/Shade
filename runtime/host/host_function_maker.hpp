//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_MAKER_HPP
#define SHADE_HOST_FUNCTION_MAKER_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

#include "host_call_guard.hpp"
#include "host_declaration.hpp"
#include "host_function.hpp"
#include "host_type.hpp"

namespace shade {
    class runtime;

    /// Makes a function that generated code can call out of a function of C++. See /docs/runtime/external-functions.md#registering-a-host-function.
    template <auto function, typename type = decltype(function)>
    struct host_function_maker {
        static_assert(sizeof(type) == 0, "Only an ordinary function can be registered.");
    };

    template <auto function, bool receives_runtime, typename result, typename... parameters>
    struct host_function_maker_for {
        private:
            static constexpr bool has_result_in_memory = [] {
                if constexpr (std::is_void_v<result>) {
                    return false;
                } else {
                    return host_type<result>::is_in_memory;
                }
            }();

            /// The first place of each argument. The address for a result in memory comes first.
            static constexpr std::array<size_t, sizeof...(parameters)> places = [] {
                std::array<size_t, sizeof...(parameters)> result_places{};
                [[maybe_unused]] size_t index = 0;
                [[maybe_unused]] size_t place = has_result_in_memory ? 1 : 0;
                ((result_places[index++] = place, place += host_type<parameters>::place_count), ...);

                return result_places;
            }();

            template <size_t... indexes>
            static result call_function(runtime &owner, [[maybe_unused]] const uint64_t *arguments, std::index_sequence<indexes...>) {
                if constexpr (receives_runtime) {
                    return function(owner, host_type<parameters>::load(arguments + places[indexes], owner)...);
                } else {
                    return function(host_type<parameters>::load(arguments + places[indexes], owner)...);
                }
            }

            static bool call(void *context, const uint64_t *arguments, [[maybe_unused]] uint64_t *result_memory) {
                auto &owner = *static_cast<runtime *>(context);

                return host_call_guard::run(owner, [&] {
                    constexpr auto indexes = std::index_sequence_for<parameters...>();

                    if constexpr (std::is_void_v<result>) {
                        call_function(owner, arguments, indexes);
                    } else if constexpr (has_result_in_memory) {
                        std::remove_const_t<result> value = call_function(owner, arguments, indexes);
                        host_type<std::remove_const_t<result>>::store_at(reinterpret_cast<void *>(arguments[0]), value);
                    } else {
                        result value = call_function(owner, arguments, indexes);
                        host_type<result>::store(result_memory, value);
                    }
                });
            }

        public:
            static host_function make(const std::string_view path, const bool is_optional) {
                return {.types = host_declaration::create<result, parameters...>(path), .call = &call, .is_optional = is_optional};
            }
    };

    template <auto function, typename result, typename... parameters>
    struct host_function_maker<function, result (*)(parameters...)> : host_function_maker_for<function, false, result, parameters...> {
    };

    template <auto function, typename result, typename... parameters>
    struct host_function_maker<function, result (*)(parameters...) noexcept> : host_function_maker_for<function, false, result, parameters...> {
    };

    template <auto function, typename result, typename... parameters>
    struct host_function_maker<function, result (*)(runtime &, parameters...)> : host_function_maker_for<function, true, result, parameters...> {
    };

    template <auto function, typename result, typename... parameters>
    struct host_function_maker<function, result (*)(runtime &, parameters...) noexcept> : host_function_maker_for<function, true, result, parameters...> {
    };
} // shade

#endif //SHADE_HOST_FUNCTION_MAKER_HPP
