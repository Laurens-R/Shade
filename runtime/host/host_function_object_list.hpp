//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_OBJECT_LIST_HPP
#define SHADE_HOST_FUNCTION_OBJECT_LIST_HPP

#include "host_function_object.hpp"

namespace shade {
    /// The function values of the host that have not been released. It does not own their memory. See /docs/runtime/external-functions.md#at-the-end-of-the-program.
    class host_function_object_list {
        private:
            host_function_object *p_first = nullptr;

        public:
            void add(host_function_object &object);
            void remove(const host_function_object &object);

            /// Takes the object off the list, and destroys its callable. Passes on an exception of that.
            void destroy(host_function_object &object);
            /// Does the same for all objects. A callable can change the list meanwhile. An exception of one does not stop the others.
            void destroy_all() noexcept;
    };
} // shade

#endif //SHADE_HOST_FUNCTION_OBJECT_LIST_HPP
