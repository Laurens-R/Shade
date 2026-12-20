//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_PARENT_TYPE_HPP
#define SHADE_PARENT_TYPE_HPP

#include "../../meta/generic_scope.hpp"

namespace shade {
    struct module_definition;
    struct type_definition;

    enum class host_type {
        module,
        /// The body of a module-level statement, or the header of a `for` there. A new variable only exists in that block.
        module_block,
        type,
        function,
        /// The type of a field, parameter, return value or module variable. The types of variables are not all known there.
        declaration
    };

    /// The code that an expression belongs to. The environment is the definition of the host, or a `declaration_scope`.
    struct code_host {
        host_type type;
        void *environment;
    };

    /// Where the names in the type of a declaration, or in the value of a name of an enum, are looked up.
    struct declaration_scope {
        module_definition *module;
        generic_scope generics;
        /// Only for the value of a name of an enum: that enum, of which the names cannot be used in it.
        const type_definition *enum_definition = nullptr;
    };

    /// The host for the code in a block that belongs to a statement of the given host.
    constexpr host_type get_block_host(const host_type host_environment_type) {
        return host_environment_type == host_type::module ? host_type::module_block : host_environment_type;
    }
} // shade

#endif //SHADE_PARENT_TYPE_HPP
