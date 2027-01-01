//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "console_input.hpp"

#include <cstdint>
#include <istream>
#include <string>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/utils/unicode.hpp>

#include "console_reader.hpp"
#include "error_codes.hpp"
#include "error_report.hpp"
#include "line_reader.hpp"

namespace shade {
    namespace {
        runtime_string read_line(runtime &runtime) {
            const auto line = line_reader::read(console_reader::get_input());

            return line ? runtime.create_string(*line) : nullptr;
        }

        /// Whether the byte continues the character, or the start of one, in the text.
        bool belongs_to_character(const std::string &text, const char byte) {
            return unicode::read_first_character(text + byte).byte_count > text.length();
        }

        char32_t read_character(runtime &runtime, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            using traits = std::istream::traits_type;
            auto &input = console_reader::get_input();
            char byte;

            if (!input.get(byte)) {
                error_report::write(runtime, error_code, error_text, error_codes::console::end_of_input, "There is nothing left to read.");

                return 0;
            }

            std::string text(1, byte);

            //looking at the next byte can wait for the user, so not after a complete character
            while (!unicode::decode_first_character(text)) {
                const auto next = input.peek();

                if (traits::eq_int_type(next, traits::eof()) || !belongs_to_character(text, traits::to_char_type(next))) {
                    break;
                }

                text += traits::to_char_type(input.get());
            }

            return unicode::read_first_character(text).code_point;
        }
    }

    void console_input::add(runtime &runtime) {
        runtime.add_optional_function<&read_line>("std::console::read_line");
        runtime.add_optional_function<&read_character>("std::console::read_one_character");
    }
} // shade
