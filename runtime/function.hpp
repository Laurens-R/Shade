//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_HPP
#define SHADE_FUNCTION_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include "function_call.hpp"
#include "host/host_type.hpp"

namespace shade {
    template <typename type>
    class function;
    class runtime;

    /// A function in Shade that the host can call. It does not own anything, and must not be called after its `runtime` has been destroyed. See /docs/runtime/external-functions.md#calling-shade.
    template <typename result, typename... parameters>
    class function<result(parameters...)> {
        private:
            //the same layout as in Shade, see /docs/compiler/function-values.md#the-value

            uint64_t p_call_address = 0;
            uint64_t p_object_address = 0;

            result call(runtime &owner, typename host_type<parameters>::argument &&...values) const {
                //the first place is for the address of a result in memory
                std::array<uint64_t, 1 + (0 + ... + host_type<parameters>::place_count)> places{};
                [[maybe_unused]] size_t place = 1;
                ((host_type<parameters>::store(&places[place], values), place += host_type<parameters>::place_count), ...);
                const auto arguments = std::span(places).subspan(1);

                if constexpr (std::is_void_v<result>) {
                    function_call::run(owner, p_call_address, arguments, {});
                } else if constexpr (host_type<result>::is_in_memory) {
                    using memory_type = host_type<result>::memory_type;
                    alignas(memory_type) std::array<std::byte, sizeof(memory_type)> memory{};
                    places[0] = reinterpret_cast<uint64_t>(memory.data());
                    function_call::run(owner, p_call_address, places, {});

                    return host_type<result>::load_from(memory.data(), owner);
                } else {
                    std::array<uint64_t, host_type<result>::place_count> results{};
                    function_call::run(owner, p_call_address, arguments, results);

                    return host_type<result>::load(results.data(), owner);
                }
            }

        public:
            /// A function that is null.
            explicit function() = default;

            explicit function(const uint64_t call_address, const uint64_t object_address) : p_call_address(call_address), p_object_address(object_address) {
            }

            explicit operator bool() const {
                return p_call_address != 0;
            }

            /// Throws a `runtime_error` or `program_exit` if the program ends, or has ended before. Also throws a `runtime_error` if a `shade::value` has been moved already. C++ then still releases all other arguments.
            result operator()(parameters... values) const {
                //before Shade becomes the owner of the arguments
                auto &owner = function_call::check(p_call_address);
                //nobody would release the arguments that Shade already owns if a later one fails
                (argument_check<parameters>::check(values), ...);

                return call(owner, typename host_type<parameters>::argument(values)...);
            }
    };

    static_assert(sizeof(function<void()>) == 16, "A function value takes 16 bytes in Shade.");
} // shade

#endif //SHADE_FUNCTION_HPP
