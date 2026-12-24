//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPE_NAME_HPP
#define SHADE_TYPE_NAME_HPP

#include <string>
#include <typeindex>

namespace shade {
    /// The name of a type of C++, for an error text. Every platform has its own implementation.
    std::string get_type_name(std::type_index type);
} // shade

#endif //SHADE_TYPE_NAME_HPP
