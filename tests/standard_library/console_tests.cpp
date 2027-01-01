//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <filesystem>
#include <ios>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <lib/std/native/error_codes.hpp>
#include <shared/platform.hpp>

#include "../shared/runtime/run_process.hpp"
#include "../source/source_folder.hpp"
#include "standard_program.hpp"

using namespace std::string_view_literals;

namespace {
    constexpr std::string_view import = "import \"$lib/std/console.shade\";\n";

    struct console_result {
        std::string description{};
        std::string output{};
        std::string errors{};

        bool operator==(const console_result &) const = default;
    };

    std::ostream &operator<<(std::ostream &stream, const console_result &result) {
        return stream << result.description << "\noutput:\n" << result.output << "\nerrors:\n" << result.errors;
    }

    /// Gives `std::cin` another text until the end of the scope.
    class replaced_input {
        private:
            std::istringstream p_text;
            std::streambuf *p_previous;

        public:
            explicit replaced_input(const std::string_view text) : p_text(std::string(text)), p_previous(std::cin.rdbuf(p_text.rdbuf())) {
            }

            ~replaced_input() {
                //this also removes the state of the end of the input
                std::cin.rdbuf(p_previous);
            }

            replaced_input(const replaced_input &) = delete;
            replaced_input &operator=(const replaced_input &) = delete;
    };

    /// Adds everything that a stream writes to a text until the end of the scope, and the mark each time that it is flushed.
    class recorded_output : public std::streambuf {
        private:
            std::ostream &p_stream;
            std::string &p_record;
            std::string_view p_flush_mark;
            std::streambuf *p_previous;

        protected:
            int_type overflow(const int_type character) override {
                p_record += traits_type::to_char_type(character);

                return character;
            }

            int sync() override {
                p_record += p_flush_mark;

                return 0;
            }

        public:
            explicit recorded_output(std::ostream &stream, std::string &record, const std::string_view flush_mark) : p_stream(stream), p_record(record), p_flush_mark(flush_mark), p_previous(stream.rdbuf(this)) {
            }

            ~recorded_output() override {
                p_stream.rdbuf(p_previous);
            }

            recorded_output(const recorded_output &) = delete;
            recorded_output &operator=(const recorded_output &) = delete;
    };

    console_result run_console(const std::string_view statements, const std::string_view input, const bool is_debug_build) {
        const replaced_input replaced(input);
        testing::internal::CaptureStdout();
        testing::internal::CaptureStderr();
        const auto description = describe_standard_run(std::string(import) + std::string(statements), is_debug_build);
        std::cout.flush();

        return {.description = description, .output = testing::internal::GetCapturedStdout(), .errors = testing::internal::GetCapturedStderr()};
    }

    void expect_console(const std::string_view statements, const console_result &result, const std::string_view input = "") {
        SCOPED_TRACE(statements);
        EXPECT_EQ(run_console(statements, input, true), result) << "in a debug build";
        EXPECT_EQ(run_console(statements, input, false), result) << "in a release build";
    }

    void expect_exit_code_of_input(const std::string_view statements, const std::string_view input, const int32_t code) {
        expect_console(statements, {.description = "exit code " + std::to_string(code)}, input);
    }
}

TEST(standard_console, every_type) {
    constexpr auto values = R"(
i8 a = -128; i16 b = -32768; i32 c = -2147483648; i64 d = -9223372036854775808;
u8 e = 255; u16 f = 65535; u32 g = 4294967295; u64 h = 18446744073709551615;
f32 i = 0.1; f64 j = 2.0; bool k = true; char l = 'b'; string m = "text";
)"sv;

    for (const std::string name : {"print", "print_line", "print_error", "print_error_line"}) {
        std::string statements(values);

        for (const char variable : "abcdefghijklm"sv) {
            statements += "std::console::" + name + "(" + variable + ");\n";
        }

        const bool ends_line = name.ends_with("_line");
        std::string text;

        for (const auto value : {"-128", "-32768", "-2147483648", "-9223372036854775808", "255", "65535", "4294967295", "18446744073709551615", "0.1", "2.0", "true", "b", "text"}) {
            text += value;
            text += ends_line ? "\n" : "";
        }

        const bool is_error = name.starts_with("print_error");
        expect_console(statements, {.description = "exit code 0", .output = is_error ? "" : text, .errors = is_error ? text : ""});
    }
}

TEST(standard_console, special_numbers) {
    expect_console(R"(
f64 zero = 0.0;
std::console::print_line(1.0 / zero);
std::console::print_line(-1.0 / zero);
std::console::print_line(zero / zero);
std::console::print_line(false);
)", {.description = "exit code 0", .output = "inf\n-inf\nnan\nfalse\n"});
}

TEST(standard_console, texts) {
    //the bytes are written as they are, also a null character in the text
    expect_console(R"(
std::console::print("");
std::console::print("h\u{E9}\0\u{1F600}\n");
std::console::print_line("");
std::console::print_line("a" + 5);
std::console::print_error("\r\n");
)", {.description = "exit code 0", .output = std::string("h\xC3\xA9\0\xF0\x9F\x98\x80\n\na5\n"sv), .errors = "\r\n"});
}

TEST(standard_console, null_text) {
    for (const std::string name : {"print", "print_line", "print_error", "print_error_line"}) {
        expect_console("string text;\n\nstd::console::" + name + "(text);", {.description = "runtime error: main.shade:4: A value that is null is used."});
    }
}

TEST(standard_console, flush) {
    expect_console(R"(
std::console::print("a");
std::result flushed = std::console::flush();
if (!flushed.is_ok() || flushed.error_text != null) { exit 1; }
std::console::print("b");
exit 5;
)", {.description = "exit code 5", .output = "ab"});
}

TEST(standard_console, flush_after_a_failure) {
    for (const bool is_debug_build : {true, false}) {
        std::cout.setstate(std::ios::badbit);
        const auto description = describe_standard_run(std::string(import) + R"(
std::result flushed = std::console::flush();
if (flushed.is_ok() || flushed.error_text != "The standard output cannot be written.") { exit 100; }
exit i32(flushed.error_code);
)", is_debug_build);
        std::cout.clear();
        EXPECT_EQ(description, "exit code " + std::to_string(shade::error_codes::other));
    }
}

TEST(standard_console, error_codes) {
    const auto expect_code = [](const std::string &name, const uint32_t code) {
        expect_console("exit i32(std::console::errors::" + name + ");", {.description = "exit code " + std::to_string(code)});
    };

    expect_code("other", shade::error_codes::other);
    expect_code("no_space", shade::error_codes::no_space);
    expect_code("end_of_input", shade::error_codes::console::end_of_input);
}

TEST(standard_console, read_line) {
    constexpr auto statements = R"(
string line = std::console::read_line();

while (line != null) {
    std::console::print("[" + line + "]");
    line = std::console::read_line();
}

if (std::console::read_line() != null) { exit 1; }
)"sv;
    const auto expect_lines = [&](const std::string_view input, const std::string_view output) {
        SCOPED_TRACE(input);
        expect_console(statements, {.description = "exit code 0", .output = std::string(output)}, input);
    };

    expect_lines("", "");
    expect_lines("\n", "[]");
    expect_lines("a", "[a]");
    expect_lines("a\n", "[a]");
    expect_lines("a\n\nb", "[a][][b]");
    //only directly before a new line
    expect_lines("a\r\n\r\nb\rc\r\nd\r", "[a][][b\rc][d\r]");
    expect_lines("h\xC3\xA9 \xF0\x9F\x98\x80\n\xFF" "a\xF0\x9F\n", "[h\xC3\xA9 \xF0\x9F\x98\x80][\xEF\xBF\xBD" "a\xEF\xBF\xBD]");
    expect_lines("a\0b\n"sv, "[a\0b]"sv);
}

TEST(standard_console, read_character) {
    constexpr auto statements = R"(
std::result<char> next = std::console::read_character();

while (next.is_ok()) {
    std::console::print(i32(next.value));
    std::console::print(" ");
    next = std::console::read_character();
}

if (next.error_code != std::console::errors::end_of_input || next.error_text != "There is nothing left to read." || next.value != '\0') { exit 1; }
if (std::console::read_line() != null) { exit 2; }
)"sv;
    const auto expect_characters = [&](const std::string_view input, const std::string_view output) {
        SCOPED_TRACE(input);
        expect_console(statements, {.description = "exit code 0", .output = std::string(output)}, input);
    };

    expect_characters("", "");
    expect_characters("a\r\n\0"sv, "97 13 10 0 ");
    //the first and the last character of each size
    expect_characters("\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBF\xF0\x90\x80\x80\xF4\x8F\xBF\xBF", "127 128 2047 2048 65535 65536 1114111 ");
    //one replacement character for the start of a character that is not complete, and for every other byte
    expect_characters("\xF0\x9F\x98" "a", "65533 97 ");
    expect_characters("\xF0\x9F\x98", "65533 ");
    expect_characters("\xE2\x82\xC3\xA9", "65533 233 ");
    expect_characters("\xED\xA0\x80" "a", "65533 65533 65533 97 ");
    expect_characters("\xFF\x80", "65533 65533 ");
}

TEST(standard_console, lines_and_characters_in_turns) {
    expect_exit_code_of_input(R"(
if (std::console::read_character().value != 'a') { exit 1; }
if (std::console::read_line() != "b") { exit 2; }
if (std::console::read_character().value != '\u{E9}') { exit 3; }
if (std::console::read_character().value != '\n') { exit 4; }
if (std::console::read_line() != "c") { exit 5; }
if (std::console::read_line() != null) { exit 6; }
exit 42;
)", "ab\n\xC3\xA9\nc", 42);
}

TEST(standard_console, as_a_value) {
    //a function that shares its name needs a lambda around it
    expect_console(R"(
func call(ref func(string) f, ref func() -> string get) { f(get()); }
call((string text) { std::console::print_line(text); }, std::console::read_line);
)", {.description = "exit code 0", .output = "hello\n"}, "hello\n");
}

TEST(standard_console, waiting_output_comes_first) {
    for (const bool is_debug_build : {true, false}) {
        std::string record;
        std::string description;

        {
            const replaced_input input("x\ny");
            const recorded_output output(std::cout, record, "|");
            const recorded_output errors(std::cerr, record, "");
            description = describe_standard_run(std::string(import) + R"(
std::console::print("a");
std::console::print("b");
std::console::print_error("c");
std::console::print("d");
std::console::read_line();
std::console::print("e");
std::console::read_character();
std::console::print("f");
std::console::flush();
)", is_debug_build);
        }

        EXPECT_EQ(description, "exit code 0");
        EXPECT_EQ(record, "ab|cd|e|f|");
    }
}

TEST(standard_console, process) {
    const source_folder folder;
    folder.add("input.txt", "W\xC3\xA9\r\nz");
    folder.add("main.shade", std::string(import) + R"(
std::console::print("Name: ");
string name = std::console::read_line();
std::console::print_line(name);
std::console::print_error_line(std::console::read_character().value);
if (std::console::read_line() == null) { exit 3; }
)");
    const auto name = "shade" + std::string(shade::get_properties(shade::current_platform).executable_extension);
    const auto command = std::filesystem::path(SHADE_TEST_COMMAND_FOLDER) / name;
    const process_result expected = {.exit_code = 3, .output = "Name: W\xC3\xA9\n", .errors = "z\n"};
    EXPECT_EQ(run_process(folder, command.string(), {folder.get("main.shade").string()}, std::filesystem::current_path(), folder.get("input.txt")), expected);
}
