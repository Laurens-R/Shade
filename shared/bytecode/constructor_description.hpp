//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CONSTRUCTOR_DESCRIPTION_HPP
#define SHADE_CONSTRUCTOR_DESCRIPTION_HPP

#include <optional>
#include <string>
#include <vector>

#include "bytecode_number.hpp"

namespace shade {
    /// A constructor that the host can call. Its first parameter in the bytecode is the address of the new value.
    struct constructor_description {
        /// As in a `function_declaration`.
        std::vector<std::string> parameter_types{};
        /// Empty if a release build has removed it.
        std::optional<function_number> function{};

        bool operator==(const constructor_description &) const = default;
    };
} // shade

#endif //SHADE_CONSTRUCTOR_DESCRIPTION_HPP
