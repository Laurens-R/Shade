//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "host_value_calls.hpp"

#include "../runtime.hpp"
#include "host_call_guard.hpp"
#include "host_function_object.hpp"

namespace shade {
    bool host_value_calls::call(void *const context, const uint64_t *const arguments, uint64_t *const result) {
        auto &owner = *static_cast<runtime *>(context);
        auto &object = *reinterpret_cast<host_function_object *>(arguments[0]);

        return host_call_guard::run(owner, [&] { object.call(owner, object.get_callable(), arguments + 1, result); });
    }

    bool host_value_calls::release(void *const context, const uint64_t *const arguments, uint64_t *) {
        auto &owner = *static_cast<runtime *>(context);
        auto &object = *reinterpret_cast<host_function_object *>(arguments[0]);

        return host_call_guard::run(owner, [&] { owner.p_host_objects.destroy(object); });
    }
} // shade
