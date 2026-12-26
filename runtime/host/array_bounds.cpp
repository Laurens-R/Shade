//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "array_bounds.hpp"

#include <string>

#include <compiler/backend/execution_error.hpp>

#include "../error_texts.hpp"
#include "../runtime_error.hpp"
#include "null_reference.hpp"

namespace shade {
    void array_bounds::check(const void *const address, const uint64_t length, const uint64_t index) {
        if (address == nullptr) {
            null_reference::fail();
        }

        if (index >= length) {
            throw runtime_error(std::string(error_texts::get_text(execution_error_kind::index_out_of_bounds)), "", 0);
        }
    }
} // shade
