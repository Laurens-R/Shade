//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTE_WRITER_HPP
#define SHADE_BYTE_WRITER_HPP

#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "../bytecode_number.hpp"
#include "stored_enum.hpp"

namespace shade {
    /// Writes each kind of value of a file with bytecode. The methods `exchange` have the same names in `byte_reader`, so that `bytecode_fields` describes writing and reading at once. See /docs/compiler/code-generation/bytecode-file.md#layout.
    class byte_writer {
        private:
            std::vector<std::byte> p_bytes;

            void write_byte(uint8_t value);
            void write_number(uint64_t number);

        public:
            [[nodiscard]] const std::vector<std::byte> &get_bytes() const;

            /// Gives the bytes away. The writer is empty after it.
            [[nodiscard]] std::vector<std::byte> take_bytes();

            void write_bytes(std::span<const std::byte> bytes);

            /// Writes a number that always takes all of its bytes, with the lowest one first.
            template <std::unsigned_integral type>
            void write_fixed(const type number) {
                for (size_t index = 0; index < sizeof(type); ++index) {
                    write_byte(static_cast<uint8_t>(number >> index * CHAR_BIT));
                }
            }

            void exchange(const bool &value);
            void exchange(const int64_t &number);
            void exchange(const std::string &text);

            template <std::unsigned_integral type>
            void exchange(const type &number) {
                write_number(number);
            }

            template <bytecode_number type>
            void exchange(const type &number) {
                write_number(std::to_underlying(number));
            }

            template <stored_enum type>
            void exchange(const type &value) {
                write_byte(std::to_underlying(value));
            }

            /// The action writes one element.
            template <typename type, typename action>
            void exchange(const std::vector<type> &list, const action &exchange_element) {
                write_number(list.size());

                for (const auto &element : list) {
                    exchange_element(element);
                }
            }

            /// The action writes the value if there is one.
            template <typename type, typename action>
            void exchange(const std::optional<type> &value, const action &exchange_value) {
                exchange(value.has_value());

                if (value) {
                    exchange_value(*value);
                }
            }

            /// For a number that can be `no_register` or `no_position`. That is the highest number, so it becomes 0 here and every other one is 1 higher.
            template <bytecode_number type>
            void exchange_optional_number(const type &number) {
                write_number(std::to_underlying(number) + uint32_t{1});
            }
    };
} // shade

#endif //SHADE_BYTE_WRITER_HPP
