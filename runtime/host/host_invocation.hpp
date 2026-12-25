//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_HOST_INVOCATION_HPP
#define SHADE_HOST_INVOCATION_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>

#include "host_type.hpp"

namespace shade {
    class runtime;

    /// Calls a function or function object of C++ with the values that generated code has stored in memory. See /docs/runtime/external-functions.md#registering-a-host-function.
    template <bool receives_runtime, typename result, typename... parameters>
    class host_invocation {
        private:
            /// The caller gets a copy, so it does not matter whether that is constant.
            using result_type = std::remove_const_t<result>;

            static constexpr bool has_result_in_memory = [] {
                if constexpr (std::is_void_v<result>) {
                    return false;
                } else {
                    return host_type<result_type>::is_in_memory;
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
            static result call(runtime &owner, auto &function, [[maybe_unused]] const uint64_t *arguments, std::index_sequence<indexes...>) {
                if constexpr (receives_runtime) {
                    return std::invoke_r<result>(function, owner, host_type<parameters>::load(arguments + places[indexes], owner)...);
                } else {
                    return std::invoke_r<result>(function, host_type<parameters>::load(arguments + places[indexes], owner)...);
                }
            }

        public:
            /// Passes on an exception of the function. A result in registers is stored at the last address.
            static void run(runtime &owner, auto &&function, const uint64_t *arguments, [[maybe_unused]] uint64_t *result_memory) {
                constexpr auto indexes = std::index_sequence_for<parameters...>();

                if constexpr (std::is_void_v<result>) {
                    call(owner, function, arguments, indexes);
                } else {
                    result_type value = call(owner, function, arguments, indexes);

                    if constexpr (has_result_in_memory) {
                        host_type<result_type>::store_at(reinterpret_cast<void *>(arguments[0]), value);
                    } else {
                        host_type<result_type>::store(result_memory, value);
                    }
                }
            }
    };
} // shade

#endif //SHADE_HOST_INVOCATION_HPP
