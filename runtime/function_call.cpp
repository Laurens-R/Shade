//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_call.hpp"

#include <compiler/backend/targets/native/function_origin.hpp>

#include "host/null_reference.hpp"
#include "runtime.hpp"

namespace shade {
    runtime &function_call::check(const uint64_t function_address) {
        if (function_address == 0) {
            null_reference::fail();
        }

        auto &owner = *static_cast<runtime *>(function_origin::get(function_address).owner);
        owner.check_is_callable();

        return owner;
    }

    void function_call::run(runtime &owner, const uint64_t function_address, const std::span<const uint64_t> arguments, const std::span<uint64_t> results) {
        owner.call(function_origin::get(function_address).function, arguments, results);
    }
} // shade
