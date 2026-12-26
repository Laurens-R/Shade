//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_DEFINITION_POINTER_HPP
#define SHADE_DEFINITION_POINTER_HPP

#include <variant>

namespace shade {
    struct function_definition;
    struct module_definition;
    struct type_definition;

    /// A definition that contains other code.
    using definition_pointer = std::variant<module_definition *, type_definition *, function_definition *>;
} // shade

#endif //SHADE_DEFINITION_POINTER_HPP
