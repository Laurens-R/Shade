//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "runtime_string.hpp"

#include <utility>

#include <shared/utils/text_header.hpp>
#include <shared/utils/unicode.hpp>

#include "host/array_bounds.hpp"
#include "host/null_reference.hpp"
#include "host/value_release.hpp"

namespace shade {
    runtime_string::runtime_string(const stored_string &text) : p_text(text) {
    }

    runtime_string::runtime_string(std::nullptr_t) {
    }

    runtime_string::runtime_string(const runtime_string &other) noexcept : p_text(other.p_text) {
        if (p_text.address != 0) {
            text_header::find(p_text.address)->use_count++;
        }
    }

    runtime_string::runtime_string(runtime_string &&other) noexcept : p_text(std::exchange(other.p_text, {})) {
    }

    runtime_string &runtime_string::operator=(const runtime_string &other) noexcept {
        //also correct if both are the same string
        return *this = runtime_string(other);
    }

    runtime_string &runtime_string::operator=(runtime_string &&other) noexcept {
        auto value = std::move(other);
        std::swap(p_text, value.p_text);

        return *this;
    }

    runtime_string::~runtime_string() {
        release();
    }

    void runtime_string::check() const {
        if (p_text.address == 0) {
            null_reference::fail();
        }
    }

    void runtime_string::move_to(uint64_t *const memory) {
        const auto text = std::exchange(p_text, {});
        memory[0] = text.address;
        memory[1] = text.length;
    }

    void runtime_string::release() noexcept {
        if (const auto text = std::exchange(p_text, {}); text.address != 0) {
            value_release::release_text(text.address);
        }
    }

    runtime_string::operator bool() const {
        return p_text.address != 0;
    }

    size_t runtime_string::length() const {
        check();

        return text_header::find(p_text.address)->character_count;
    }

    char32_t runtime_string::operator[](const size_t index) const {
        const auto character_count = length();
        array_bounds::check(reinterpret_cast<const void *>(p_text.address), character_count, index);
        const auto text = p_text.get_text();

        //every character is then one byte
        if (character_count == text.length()) {
            return static_cast<char32_t>(text[index]);
        }

        return unicode::read_character(text, index);
    }

    std::string_view runtime_string::get_text() const {
        check();

        return p_text.get_text();
    }
} // shade
