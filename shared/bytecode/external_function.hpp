//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_FUNCTION_HPP
#define SHADE_EXTERNAL_FUNCTION_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include "c_signature.hpp"
#include "external_library.hpp"
#include "function_declaration.hpp"
#include "function_signature.hpp"

namespace shade {
    enum class external_function_kind : uint8_t {
        host,
        c_library,
        /// Calls a function value of the host. Its first argument is the address of the object. The runtime supplies this function and the next one itself, see /docs/compiler/code-generation/functions-as-values.md#values-that-the-host-makes.
        host_value_call,
        /// Destroys what a function value of the host contains. Its only argument is the address of the object.
        host_value_release
    };

    inline constexpr size_t external_function_kind_count = static_cast<size_t>(external_function_kind::host_value_release) + 1;

    /// A function that is implemented outside Shade. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    struct external_function {
        external_function_kind kind = external_function_kind::host;
        function_declaration declaration{};
        function_signature signature{};
        /// Only for a function of C.
        shade::c_signature c_signature{};
        /// Only for a function of C. At most one for each platform, and one without a platform.
        std::vector<external_library> libraries{};

        bool operator==(const external_function &) const = default;
    };
} // shade

#endif //SHADE_EXTERNAL_FUNCTION_HPP
