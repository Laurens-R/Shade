//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_FUNCTION_HPP
#define SHADE_EXTERNAL_FUNCTION_HPP

#include <cstdint>
#include <vector>

#include "c_signature.hpp"
#include "external_library.hpp"
#include "function_declaration.hpp"
#include "function_signature.hpp"

namespace shade {
    enum class external_function_kind : uint8_t {
        host,
        c_library
    };

    /// A function that is implemented outside Shade. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    struct external_function {
        external_function_kind kind = external_function_kind::host;
        function_declaration declaration{};
        function_signature signature{};
        /// Only for a function of C.
        shade::c_signature c_signature{};
        /// Only for a function of C. At most one for each platform, and one without a platform.
        std::vector<external_library> libraries{};
    };
} // shade

#endif //SHADE_EXTERNAL_FUNCTION_HPP
