//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "null_reference.hpp"

#include <string>

#include <compiler/backend/execution_error.hpp>

#include "../error_texts.hpp"
#include "../runtime_error.hpp"

namespace shade {
    void null_reference::fail() {
        throw runtime_error(std::string(error_texts::get_text(execution_error_kind::null_value)), "", 0);
    }
} // shade
