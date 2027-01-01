//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "console_output.hpp"

#include <cerrno>
#include <cstdint>
#include <format>
#include <iostream>
#include <string_view>
#include <system_error>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/utils/number_text.hpp>
#include <shared/utils/unicode.hpp>

#include "error_codes.hpp"
#include "error_report.hpp"
#include "system_errors.hpp"

namespace shade {
    namespace {
        enum class console_stream { output, errors };

        /// Where a function writes to, and what it writes after the value.
        struct print_options {
            console_stream stream;
            bool ends_line;
        };

        template <print_options options>
        void write(const std::string_view text) {
            //`std::cerr` writes what is waiting in `std::cout` first, so the order is always correct
            auto &stream = options.stream == console_stream::output ? std::cout : std::cerr;
            stream << text;

            if constexpr (options.ends_line) {
                stream << '\n';
            }
        }

        template <print_options options, typename type>
        void print(const type value) {
            write<options>(number_text::get(value));
        }

        template <print_options options>
        void print_character(const char32_t value) {
            //one that was inside a struct or array of the host has not been checked
            const auto character = unicode::encode_character(unicode::replace_invalid_code_point(value));
            write<options>({character.bytes.data(), character.byte_count});
        }

        template <print_options options>
        void print_string(const runtime_string value) {
            write<options>(value.get_text());
        }

        template <print_options options, typename... types>
        void add_numbers(runtime &runtime, const std::string_view path) {
            (runtime.add_optional_function<&print<options, types>>(path), ...);
        }

        template <print_options options>
        void add_print(runtime &runtime, const std::string_view path) {
            add_numbers<options, int8_t, int16_t, int32_t, int64_t, uint8_t, uint16_t, uint32_t, uint64_t, float, double, bool>(runtime, path);
            runtime.add_optional_function<&print_character<options>>(path);
            runtime.add_optional_function<&print_string<options>>(path);
        }

        void flush(runtime &runtime, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            constexpr std::string_view text = "The standard output cannot be written";
            errno = 0;
            std::cout.flush();

            if (std::cout) {
                return;
            }

            //if it failed before, the reason is not known anymore
            if (errno == 0) {
                error_report::write(runtime, error_code, error_text, error_codes::other, std::format("{}.", text));
                return;
            }

            const std::error_code error(errno, std::generic_category());
            error_report::write(runtime, error_code, error_text, system_errors::get_code(error), std::format("{}: {}.", text, error.message()));
        }
    }

    void console_output::add(runtime &runtime) {
        add_print<print_options{.stream = console_stream::output, .ends_line = false}>(runtime, "std::console::print");
        add_print<print_options{.stream = console_stream::output, .ends_line = true}>(runtime, "std::console::print_line");
        add_print<print_options{.stream = console_stream::errors, .ends_line = false}>(runtime, "std::console::print_error");
        add_print<print_options{.stream = console_stream::errors, .ends_line = true}>(runtime, "std::console::print_error_line");
        runtime.add_optional_function<&flush>("std::console::flush_output");
    }
} // shade
