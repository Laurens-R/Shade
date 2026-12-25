//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_functions.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <shared/utils/number_text.hpp>
#include <shared/utils/unicode.hpp>

#include "../memory/block_header.hpp"
#include "../memory/memory_manager.hpp"
#include "stored_string.hpp"
#include "text_comparison.hpp"
#include "text_creator.hpp"

namespace shade {
    namespace {
        //every function receives the memory manager, because the adapter of the backend always passes it

        uint64_t create_text(memory_manager *const memory, const uint64_t address, const uint64_t length, const uint64_t character_count, const block_origin origin) noexcept {
            return text_creator(*memory).create(stored_string{address, length}.get_text(), character_count, origin);
        }

        uint64_t join_texts(memory_manager *const memory, const stored_string *const texts, const uint64_t text_count, const uint64_t length, const uint64_t character_count, const block_origin origin) noexcept {
            return text_creator(*memory).join({texts, text_count}, length, character_count, origin);
        }

        uint64_t equal_texts(memory_manager *, const uint64_t left, const uint64_t left_length, const uint64_t right, const uint64_t right_length) noexcept {
            return text_comparison::are_equal({left, left_length}, {right, right_length}) ? 1 : 0;
        }

        int32_t compare_texts(memory_manager *, const uint64_t left, const uint64_t left_length, const uint64_t right, const uint64_t right_length) noexcept {
            return text_comparison::compare({left, left_length}, {right, right_length});
        }

        uint64_t create_text_of_c(memory_manager *const memory, stored_string *const place, const char *const text, const block_origin origin) noexcept {
            *place = text == nullptr ? stored_string{} : text_creator(*memory).create_checked(text, origin);

            return text == nullptr || place->address != 0 ? 1 : 0;
        }

        uint32_t get_character(memory_manager *, const uint64_t address, const uint64_t length, const uint64_t index) noexcept {
            return unicode::read_character(stored_string{address, length}.get_text(), index);
        }

        uint64_t get_character_bytes(memory_manager *, const uint64_t address, const uint64_t length, const uint64_t character_count) noexcept {
            return unicode::find_character(stored_string{address, length}.get_text(), character_count);
        }

        uint64_t read_character(memory_manager *, const uint64_t address, const uint64_t length) noexcept {
            const auto character = unicode::read_first_character(stored_string{address, length}.get_text());

            return uint64_t{character.code_point} | uint64_t{character.byte_count} << 32;
        }

        uint64_t write_character(memory_manager *, char *const target, const uint32_t character) noexcept {
            const auto encoded = unicode::encode_character(unicode::replace_invalid_code_point(character));
            std::memcpy(target, encoded.bytes.data(), encoded.byte_count);

            return encoded.byte_count;
        }

        template <typename type>
        uint64_t write_number(memory_manager *, char *const target, const type value) noexcept {
            return number_text::write(std::span<char, limits::loose_text_size>(target, limits::loose_text_size), value);
        }
    }

    void text_functions::add(runtime_function_table &table) {
        const auto add = [&](const runtime_function function, const auto address) {
            table.addresses[static_cast<size_t>(function)] = reinterpret_cast<uint64_t>(address);
        };

        add(runtime_function::create_text, &create_text);
        add(runtime_function::join_texts, &join_texts);
        add(runtime_function::equal_texts, &equal_texts);
        add(runtime_function::compare_texts, &compare_texts);
        add(runtime_function::create_text_of_c, &create_text_of_c);
        add(runtime_function::get_character, &get_character);
        add(runtime_function::get_character_bytes, &get_character_bytes);
        add(runtime_function::read_character, &read_character);
        add(runtime_function::write_character, &write_character);
        add(runtime_function::write_integer, &write_number<int64_t>);
        add(runtime_function::write_unsigned, &write_number<uint64_t>);
        add(runtime_function::write_f32, &write_number<float>);
        add(runtime_function::write_f64, &write_number<double>);
    }
} // shade
