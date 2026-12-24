//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "runtime_function.hpp"

#include <array>

#include "bytecode_type.hpp"

namespace shade {
    namespace {
        struct runtime_function_properties {
            std::string_view name;
            function_signature signature;
        };

        const runtime_function_properties &get_properties(const runtime_function function) {
            //in the order of the enum
            static const std::array<runtime_function_properties, runtime_function_count> properties = {{
                {.name = "allocate", .signature = {.parameters = {bytecode_type::i64}, .results = {bytecode_type::address}}},
                {.name = "allocate_array", .signature = {.parameters = {bytecode_type::i64, bytecode_type::i64}, .results = {bytecode_type::address}}},
                {.name = "free_block", .signature = {.parameters = {bytecode_type::address}}},
                {.name = "get_first_released", .signature = {.results = {bytecode_type::address}}},
                {.name = "add_released", .signature = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}}},
                {.name = "take_step", .signature = {.parameters = {bytecode_type::address}, .results = {bytecode_type::address}}},
                {.name = "start_watch", .signature = {.parameters = {bytecode_type::address, bytecode_type::address}}},
                {.name = "end_watch", .signature = {.parameters = {bytecode_type::address}, .results = {bytecode_type::boolean}}}
            }};

            return properties[static_cast<size_t>(function)];
        }
    }

    std::string_view get_name(const runtime_function function) {
        return get_properties(function).name;
    }

    const function_signature &get_signature(const runtime_function function) {
        return get_properties(function).signature;
    }
} // shade
