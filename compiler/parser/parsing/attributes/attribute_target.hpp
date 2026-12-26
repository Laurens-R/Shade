//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ATTRIBUTE_TARGET_HPP
#define SHADE_ATTRIBUTE_TARGET_HPP

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace shade {
    /// The kinds of declarations that an attribute can be before. See /docs/compiler/parser/attributes.md#targets.
    enum class attribute_target : uint8_t {
        function,
        method,
        constructor,
        destructor,
        struct_type,
        enum_type,
        field,
        module_variable,
        /// No attribute can be used for a module. This only exists for the error.
        module
    };

    /// The start of a sentence about the declaration, such as `A function`.
    std::string_view get_subject(attribute_target target);

    /// For an error, such as `a function in a module, a method or a struct`.
    std::string describe_targets(std::span<const attribute_target> targets);
} // shade

#endif //SHADE_ATTRIBUTE_TARGET_HPP
