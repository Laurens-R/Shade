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
                {.name = "end_watch", .signature = {.parameters = {bytecode_type::address}, .results = {bytecode_type::boolean}}},
                {.name = "create_text", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}, .results = {bytecode_type::address}}},
                {.name = "join_texts", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64, bytecode_type::i64}, .results = {bytecode_type::address}}},
                {.name = "equal_texts", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::boolean}}},
                {.name = "compare_texts", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i32}}},
                {.name = "create_text_of_c", .signature = {.parameters = {bytecode_type::address, bytecode_type::address}, .results = {bytecode_type::boolean}}},
                {.name = "get_character", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}, .results = {bytecode_type::i32}}},
                {.name = "get_character_bytes", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}, .results = {bytecode_type::i64}}},
                {.name = "read_character", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i64}}},
                {.name = "write_character", .signature = {.parameters = {bytecode_type::address, bytecode_type::i32}, .results = {bytecode_type::i64}}},
                {.name = "write_integer", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i64}}},
                {.name = "write_unsigned", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::i64}}},
                {.name = "write_f32", .signature = {.parameters = {bytecode_type::address, bytecode_type::f32}, .results = {bytecode_type::i64}}},
                {.name = "write_f64", .signature = {.parameters = {bytecode_type::address, bytecode_type::f64}, .results = {bytecode_type::i64}}}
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
