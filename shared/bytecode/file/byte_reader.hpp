//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTE_READER_HPP
#define SHADE_BYTE_READER_HPP

#include <algorithm>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../bytecode_number.hpp"
#include "stored_enum.hpp"

namespace shade {
    /// Reads what a `byte_writer` has written. The bytes can be anything: after the first mistake nothing is read anymore, and every value is empty or 0. Use `has_failed` at the end. See /docs/compiler/code-generation/bytecode-file.md#reading.
    class byte_reader {
        private:
            /// The bytes that have not been read yet. Empty after a mistake, so that every next read fails as well.
            std::span<const std::byte> p_remaining_bytes;
            bool p_has_failed = false;

            void fail();
            uint8_t read_byte();
            uint64_t read_number(uint64_t maximum);
            /// The number of elements or characters that follow. Each one takes at least one byte.
            size_t read_count();

        public:
            explicit byte_reader(std::span<const std::byte> bytes);

            [[nodiscard]] bool has_failed() const;
            [[nodiscard]] std::span<const std::byte> get_remaining_bytes() const;

            /// Returns nothing if there are not enough bytes.
            std::span<const std::byte> read_bytes(size_t count);

            /// Reads a number that always takes all of its bytes, with the lowest one first.
            template <std::unsigned_integral type>
            type read_fixed() {
                type number = 0;

                for (size_t index = 0; index < sizeof(type); ++index) {
                    number |= static_cast<type>(type{read_byte()} << index * CHAR_BIT);
                }

                return number;
            }

            void exchange(bool &value);
            void exchange(int64_t &number);
            void exchange(std::string &text);

            template <std::unsigned_integral type>
            void exchange(type &number) {
                number = static_cast<type>(read_number(std::numeric_limits<type>::max()));
            }

            template <bytecode_number type>
            void exchange(type &number) {
                number = create_number<type>(read_number(std::numeric_limits<uint32_t>::max()));
            }

            template <stored_enum type>
            void exchange(type &value) {
                const auto number = read_byte();

                if (number >= stored_enum_count<type>) {
                    fail();
                    return;
                }

                value = static_cast<type>(number);
            }

            /// The action reads one element.
            template <typename type, typename action>
            void exchange(std::vector<type> &list, const action &exchange_element) {
                const size_t count = read_count();
                //an element can need much more memory than bytes in the file, so a wrong count could still ask for too much. The list never asks for more than the size of the file at once, and grows if that is not enough
                list.reserve(std::min(count, p_remaining_bytes.size() / sizeof(type)));

                for (size_t index = 0; index < count && !p_has_failed; ++index) {
                    exchange_element(list.emplace_back());
                }
            }

            /// The action reads the value if there is one.
            template <typename type, typename action>
            void exchange(std::optional<type> &value, const action &exchange_value) {
                bool has_value = false;
                exchange(has_value);

                if (has_value) {
                    exchange_value(value.emplace());
                }
            }

            /// For a number that can be `no_register` or `no_position`, see `byte_writer`.
            template <bytecode_number type>
            void exchange_optional_number(type &number) {
                number = create_number<type>(static_cast<uint32_t>(read_number(std::numeric_limits<uint32_t>::max())) - uint32_t{1});
            }
    };
} // shade

#endif //SHADE_BYTE_READER_HPP
