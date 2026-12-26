//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "print_functions.hpp"

#include <cstdint>
#include <iostream>

#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/utils/cstring.hpp>
#include <shared/utils/number_text.hpp>
#include <shared/utils/unicode.hpp>

namespace shade {
    namespace {
        template <typename type>
        void print(const type value) {
            std::cout << number_text::get(value) << '\n';
        }

        void print_character(const char32_t value) {
            cstring text;
            //one that was inside a struct or array of the host has not been checked
            unicode::append_character(text, unicode::replace_invalid_code_point(value));
            text.append('\n');
            std::cout << text.to_std_string_view();
        }

        void print_string(const runtime_string value) {
            std::cout << value.get_text() << '\n';
        }

        template <typename... types>
        void add_all(runtime &runtime) {
            (runtime.add_optional_function<&print<types>>("print"), ...);
        }
    }

    void print_functions::add(runtime &runtime) {
        add_all<int8_t, int16_t, int32_t, int64_t, uint8_t, uint16_t, uint32_t, uint64_t, float, double, bool>(runtime);
        runtime.add_optional_function<&print_character>("print");
        runtime.add_optional_function<&print_string>("print");
    }
} // shade
