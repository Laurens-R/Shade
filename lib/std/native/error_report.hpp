//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ERROR_REPORT_HPP
#define SHADE_ERROR_REPORT_HPP

#include <cstdint>
#include <string_view>

#include <runtime/reference.hpp>
#include <runtime/runtime_string.hpp>

namespace shade {
    class runtime;

    /// How a host function tells that it failed, through its last two parameters. See /docs/runtime/standard-library/results.md#in-c.
    class error_report {
        public:
            static void write(runtime &runtime, const reference<uint32_t> &error_code, const reference<runtime_string> &error_text, uint32_t code, std::string_view text);
    };
} // shade

#endif //SHADE_ERROR_REPORT_HPP
