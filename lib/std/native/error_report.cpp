//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "error_report.hpp"

#include <runtime/runtime.hpp>

namespace shade {
    void error_report::write(runtime &runtime, const reference<uint32_t> &error_code, const reference<runtime_string> &error_text, const uint32_t code, const std::string_view text) {
        *error_code = code;
        *error_text = runtime.create_string(text);
    }
} // shade
