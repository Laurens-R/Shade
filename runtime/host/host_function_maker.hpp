//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_MAKER_HPP
#define SHADE_HOST_FUNCTION_MAKER_HPP

#include <cstdint>
#include <string_view>

#include "host_call_guard.hpp"
#include "host_declaration.hpp"
#include "host_function.hpp"
#include "host_invocation.hpp"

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
            static bool call(void *context, const uint64_t *arguments, uint64_t *result_memory) {
                auto &owner = *static_cast<runtime *>(context);

                return host_call_guard::run(owner, [&] { host_invocation<receives_runtime, result, parameters...>::run(owner, function, arguments, result_memory); });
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
