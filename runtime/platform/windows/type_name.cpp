//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../host/type_name.hpp"

#include <string_view>

namespace shade {
    std::string get_type_name(const std::type_index type) {
        std::string_view name = type.name();

        //the name of MSVC starts with the kind of type
        for (const std::string_view kind : {"struct ", "class ", "enum "}) {
            if (name.starts_with(kind)) {
                name.remove_prefix(kind.size());
            }
        }

        return std::string(name);
    }
} // shade
