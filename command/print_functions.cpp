//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "print_functions.hpp"

#include <cstdint>
#include <iostream>

#include <runtime/number_text.hpp>
#include <runtime/runtime.hpp>

namespace shade {
    namespace {
        template <typename type>
        void print(const type value) {
            std::cout << number_text::get(value) << '\n';
        }

        template <typename... types>
        void add_all(runtime &runtime) {
            (runtime.add_optional_function<&print<types>>("print"), ...);
        }
    }

    void print_functions::add(runtime &runtime) {
        add_all<int8_t, int16_t, int32_t, int64_t, uint8_t, uint16_t, uint32_t, uint64_t, float, double, bool>(runtime);
    }
} // shade
