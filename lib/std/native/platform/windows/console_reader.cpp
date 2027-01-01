//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../../console_reader.hpp"

#include <array>
#include <iostream>
#include <streambuf>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace shade {
    namespace {
        /// What the user types in the console, as UTF-8. `std::cin` loses the characters outside ASCII there.
        class typed_text : public std::streambuf {
            private:
                /// Windows gives this character if the user ends the input with Ctrl+Z.
                static constexpr wchar_t p_end_of_input = L'\x1A';

                HANDLE p_console;
                std::string p_text;
                /// The first half of a character of which the second half has not been read yet.
                std::wstring p_unfinished_character;

                [[nodiscard]] static std::string convert(const std::wstring &text) {
                    const auto length = static_cast<int>(text.length());
                    std::string result(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr)), '\0');
                    WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.length()), nullptr, nullptr);

                    return result;
                }

            protected:
                int_type underflow() override {
                    std::wstring text;

                    do {
                        std::array<wchar_t, 1024> characters;
                        DWORD count = 0;

                        if (ReadConsoleW(p_console, characters.data(), static_cast<DWORD>(characters.size()), &count, nullptr) == 0 || count == 0 || characters.front() == p_end_of_input) {
                            return traits_type::eof();
                        }

                        text = p_unfinished_character + std::wstring(characters.data(), count);
                        p_unfinished_character.clear();
                        //the console ends a line with `\r\n`
                        std::erase(text, L'\r');

                        if (!text.empty() && IS_HIGH_SURROGATE(text.back())) {
                            p_unfinished_character = text.back();
                            text.pop_back();
                        }
                    } while (text.empty());

                    p_text = convert(text);
                    setg(p_text.data(), p_text.data(), p_text.data() + p_text.length());

                    return traits_type::to_int_type(p_text.front());
                }

            public:
                explicit typed_text(const HANDLE console) : p_console(console) {
                }
        };

        bool is_console(const HANDLE input) {
            DWORD mode = 0;

            return GetConsoleMode(input, &mode) != 0;
        }
    }

    std::istream &console_reader::get_input() {
        static const HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);

        if (!is_console(handle)) {
            return std::cin;
        }

        static typed_text text(handle);
        static std::istream input(&text);
        input.tie(&std::cout);

        return input;
    }
} // shade
