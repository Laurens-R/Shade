//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "host_function_object_list.hpp"

namespace shade {
    void host_function_object_list::add(host_function_object &object) {
        object.previous = nullptr;
        object.next = p_first;

        if (p_first != nullptr) {
            p_first->previous = &object;
        }

        p_first = &object;
    }

    void host_function_object_list::remove(const host_function_object &object) {
        if (object.previous != nullptr) {
            object.previous->next = object.next;
        } else {
            p_first = object.next;
        }

        if (object.next != nullptr) {
            object.next->previous = object.previous;
        }
    }

    void host_function_object_list::destroy(host_function_object &object) {
        //first, because the callable can change the list, and must never be destroyed twice
        remove(object);
        object.destroy(object.get_callable());
    }

    void host_function_object_list::destroy_all() noexcept {
        while (p_first != nullptr) {
            try {
                destroy(*p_first);
            } catch (...) {
            }
        }
    }
} // shade
