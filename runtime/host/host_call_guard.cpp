//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "host_call_guard.hpp"

#include <compiler/backend/execution_error.hpp>

#include "../error_texts.hpp"
#include "../runtime.hpp"

namespace shade {
    void host_call_guard::fail(runtime &owner, const std::string &text) {
        //the first error counts, and an exception of a program that has ended is only passed on
        if (!has_ended(owner)) {
            owner.p_external_failure = text;
        }
    }

    void host_call_guard::fail(runtime &owner) {
        fail(owner, std::string(error_texts::get_text(execution_error_kind::external_function_failed)));
    }

    bool host_call_guard::has_ended(const runtime &owner) {
        return owner.p_state == program_state::ended || owner.p_external_failure;
    }
} // shade
