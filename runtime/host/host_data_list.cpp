//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "host_data_list.hpp"

#include <algorithm>
#include <utility>

namespace shade {
    void *host_data_list::find(const std::type_index type) const {
        const auto result = std::ranges::find(p_objects, type, &host_data::type);

        return result == p_objects.end() ? nullptr : result->object.get();
    }

    void host_data_list::add(const std::type_index type, owned_object object) {
        p_objects.push_back({.type = type, .object = std::move(object)});
    }

    void host_data_list::destroy_all() {
        while (!p_objects.empty()) {
            //first off the list, because the destructor can use the list itself
            const auto last = std::move(p_objects.back());
            p_objects.pop_back();
        }
    }
} // shade
