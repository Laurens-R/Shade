//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_RUNTIME_STRING_HPP
#define SHADE_RUNTIME_STRING_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "text/stored_string.hpp"

namespace shade {
    class object_creator;
    class value_release;
    template <typename type>
    struct host_type;

    /// A `string` of Shade. A copy uses the same text, which never changes, and the last string that uses a text gives its memory back. It must not exist longer than its `runtime`. See /docs/runtime/strings.md#host.
    class runtime_string {
        private:
            //the same layout as in Shade, see /docs/language/types/layout.md#layout
            stored_string p_text;

            /// Becomes one of the strings that are counted for the text.
            explicit runtime_string(const stored_string &text);

            void check() const;
            /// Makes this memory the string that is counted, so that the string becomes null.
            void move_to(uint64_t *memory);
            /// The string becomes null.
            void release() noexcept;

            template <typename type>
            friend struct host_type;
            friend class object_creator;
            friend class value_release;

        public:
            /// A string that is null.
            runtime_string() = default;
            runtime_string(std::nullptr_t);
            runtime_string(const runtime_string &other) noexcept;
            runtime_string(runtime_string &&other) noexcept;
            runtime_string &operator=(const runtime_string &other) noexcept;
            runtime_string &operator=(runtime_string &&other) noexcept;
            ~runtime_string();

            /// Whether it is not null. An empty text is not null.
            explicit operator bool() const;

            /// The number of characters. Throws a `runtime_error` if the string is null.
            [[nodiscard]] size_t length() const;

            /// The character with this index. If the text has other characters than ASCII, it is read from the start. Throws a `runtime_error` if the string is null, or if the index is out of bounds.
            char32_t operator[](size_t index) const;

            /// The bytes, without a copy. They exist as long as a string uses the text. Throws a `runtime_error` if the string is null.
            [[nodiscard]] std::string_view get_text() const;
    };

    static_assert(sizeof(runtime_string) == 16 && std::is_standard_layout_v<runtime_string>, "A string takes 16 bytes in Shade, and must be possible as a field of a registered struct.");
} // shade

#endif //SHADE_RUNTIME_STRING_HPP
