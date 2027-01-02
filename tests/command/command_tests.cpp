//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>
#include <cli/command_folder.hpp>
#include <shared/platform.hpp>

#include "../source/source_folder.hpp"

using shade::command;

namespace {
    /// A source file that exists until the test ends.
    class source_file {
        private:
            std::filesystem::path p_path;

        public:
            explicit source_file(const std::string_view source) : p_path(std::filesystem::temp_directory_path() / (std::string("shade_command_") + testing::UnitTest::GetInstance()->current_test_info()->name() + ".shade")) {
                std::ofstream(p_path, std::ios::binary) << source;
            }

            ~source_file() {
                std::error_code error;
                std::filesystem::remove(p_path, error);
            }

            source_file(const source_file &) = delete;
            source_file &operator=(const source_file &) = delete;

            [[nodiscard]] std::string get_path() const {
                return p_path.string();
            }
    };

    /// Runs the command and compares its exit code and everything that it writes.
    void expect_output(const std::vector<std::string_view> &arguments, const int32_t exit_code, const std::string_view output) {
        std::ostringstream errors;

        EXPECT_EQ(command::run(arguments, std::cout, errors), exit_code);
        EXPECT_EQ(errors.str(), output);
    }

    /// The text of a mistake in the arguments, with the line after it.
    std::string with_usage(const std::string_view mistake) {
        return std::string(mistake) + "\nUsage: shade [--debug] [--dump-ast <path>] [--dump-bytecode <path>] [--out <path>] [--compile <path>] <file>\n       shade --test [--filter <text>] [--debug] <file or folder>\n";
    }
}

TEST(command, exit_code_of_the_program) {
    const source_file file("func main() { exit 42; }");
    const auto path = file.get_path();

    expect_output({path}, 42, "");
    expect_output({"--debug", path}, 42, "");
    expect_output({path, "--debug"}, 42, "");
}

TEST(command, program_that_finishes) {
    const source_file file("i32 a = 1;\n");
    expect_output({file.get_path()}, 0, "");
}

TEST(command, empty_file) {
    const source_file file("");
    expect_output({file.get_path()}, 0, "");
}

TEST(command, file_with_a_byte_order_mark_and_windows_line_endings) {
    const source_file file("\xEF\xBB\xBF" "i32 a = 1;\r\nexit a / (a - 1);\r\n");
    const auto path = file.get_path();
    expect_output({path}, 1, path + ":2: An integer is divided by zero.\n");
}

TEST(command, compile_errors) {
    const source_file file("i32 a = 1;\nb = 1;\n\n  c = 1;\n");
    const auto path = file.get_path();
    std::ostringstream errors;

    EXPECT_EQ(command::run(std::vector<std::string_view>{path}, std::cout, errors), 1);
    const auto text = errors.str();
    EXPECT_TRUE(text.starts_with(path + ":2:1: error: ")) << text;
    EXPECT_NE(text.find("\n" + path + ":4:3: error: "), std::string::npos) << text;
}

TEST(command, runtime_error) {
    const source_file file("i32 zero = 0;\n\nexit 1 / zero;\n");
    const auto path = file.get_path();
    expect_output({path}, 1, path + ":3: An integer is divided by zero.\n");
}

TEST(command, warnings) {
    constexpr std::string_view large_macro = "@macro func large(i32 i) -> i32 { i32[2000] x; x[i] = 1; return x[i + 1]; }\n";
    constexpr std::string_view warning = ":2: warning: This call of the macro `large` was not replaced by its code, because the macros in this function would need more than 4096 bytes of the stack.\n";

    //the exit code is that of the program
    const source_file file(std::string(large_macro) + "exit large(1) + 42;\n");
    const auto path = file.get_path();
    expect_output({path}, 42, path + std::string(warning));
    expect_output({"--debug", path}, 42, "");
}

TEST(command, warnings_come_before_a_runtime_error) {
    const source_file file("@macro func large(i32 i) -> i32 { i32[2000] x; x[i] = 1; return x[i + 1]; }\nexit 1 / large(1);\n");
    const auto path = file.get_path();
    const auto error = path + ":2: An integer is divided by zero.\n";
    expect_output({path}, 1, path + ":2: warning: This call of the macro `large` was not replaced by its code, because the macros in this function would need more than 4096 bytes of the stack.\n" + error);
    expect_output({"--debug", path}, 1, error);
}

TEST(command, file_that_cannot_be_read) {
    const auto missing = (std::filesystem::temp_directory_path() / "shade_file_that_does_not_exist.shade").string();
    expect_output({missing}, 1, missing + ": error: The file cannot be read.\n");

    const auto directory = std::filesystem::temp_directory_path().string();
    expect_output({directory}, 1, directory + ": error: The file cannot be read.\n");
}

TEST(command, wrong_use) {
    expect_output({}, 2, with_usage("There is no file to run."));
    expect_output({"--debug"}, 2, with_usage("There is no file to run."));
    expect_output({"a.shade", "b.shade"}, 2, with_usage("There is more than one file: `a.shade` and `b.shade`."));
    expect_output({"--unknown", "a.shade"}, 2, with_usage("The option `--unknown` does not exist."));
    expect_output({"--unknown"}, 2, with_usage("The option `--unknown` does not exist."));
    expect_output({""}, 2, with_usage("There is no file to run."));
}

TEST(command, print) {
    const source_file file(R"(
import "$lib/std/console.shade";
i8 a = -5;
u64 b = 18446744073709551615;
f32 c = 0.1;
std::console::print_line(a);
std::console::print_line(i32(1000));
std::console::print_line(b);
std::console::print_line(c);
std::console::print_line(2.0);
std::console::print_line(true);
)");

    testing::internal::CaptureStdout();
    expect_output({file.get_path()}, 0, "");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "-5\n1000\n18446744073709551615\n0.1\n2.0\ntrue\n");
}

TEST(command, print_characters) {
    //the boundaries of 1 to 4 bytes, and numbers that are no character
    const source_file file(R"(
import "$lib/std/console.shade";
i32[14] numbers = { 0, 0x41, 0x7F, 0x80, 0x7FF, 0x800, 0xD7FF, 0xD800, 0xDFFF, 0xE000, 0xFFFF, 0x10000, 0x10FFFF, 0x110000 };
foreach (i32 number in numbers) { std::console::print_line(char(number)); }
std::console::print_line('b');
std::console::print_line('\n');
char c = '\u{1F600}';
std::console::print_line(c);
std::console::print_line(i32('b'));
)");
    using namespace std::string_view_literals;
    constexpr auto characters = "\0\n" "A\n" "\x7F\n" "\xC2\x80\n" "\xDF\xBF\n" "\xE0\xA0\x80\n" "\xED\x9F\xBF\n" "\xEF\xBF\xBD\n" "\xEF\xBF\xBD\n" "\xEE\x80\x80\n" "\xEF\xBF\xBF\n" "\xF0\x90\x80\x80\n" "\xF4\x8F\xBF\xBF\n" "\xEF\xBF\xBD\n"sv;
    constexpr auto others = "b\n" "\n\n" "\xF0\x9F\x98\x80\n" "98\n"sv;

    testing::internal::CaptureStdout();
    expect_output({file.get_path()}, 0, "");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), std::string(characters) + std::string(others));
}

TEST(command, print_strings) {
    //the bytes are written as they are, also a null character in the text
    const source_file file(R"(
import "$lib/std/console.shade";
std::console::print_line("hello");
std::console::print_line("a" + 5);
std::console::print_line("");
std::console::print_line("h\u{E9}\0\u{1F600}\n");
string s = "a" + 0.5 + true;
std::console::print_line(s);
std::console::print_line(s + s);
)");
    using namespace std::string_view_literals;

    for (const auto &arguments : {std::vector<std::string_view>{}, std::vector{"--debug"sv}}) {
        auto all_arguments = arguments;
        const auto path = file.get_path();
        all_arguments.push_back(path);
        testing::internal::CaptureStdout();
        expect_output(all_arguments, 0, "");
        EXPECT_EQ(testing::internal::GetCapturedStdout(), "hello\na5\n\nh\xC3\xA9\0\xF0\x9F\x98\x80\n\na0.5true\na0.5truea0.5true\n"sv);
    }
}

TEST(command, print_in_a_lambda) {
    const source_file file(R"(
import "$lib/std/console.shade";
func call(ref func(string) f, string text) { f(text); f(text + "!"); }
call((string text) { std::console::print_line(text); }, "hello");
)");
    std::ostringstream errors;
    testing::internal::CaptureStdout();
    const auto exit_code = command::run(std::vector<std::string_view>{file.get_path()}, std::cout, errors);

    EXPECT_EQ(testing::internal::GetCapturedStdout(), "hello\nhello!\n");
    EXPECT_EQ(errors.str(), "");
    EXPECT_EQ(exit_code, 0);
}

TEST(command, print_chooses_the_overload) {
    const source_file file(R"(
import "$lib/std/console.shade";
i64 number = 7;
std::console::print_line(5);
std::console::print_line(number);
std::console::print_line(1.5);
std::console::print_line(true);
std::console::print_line('b');
std::console::print_line("a" + 5);
std::console::print_line("a" + 'b' + number);
std::console::print_line("text"[1]);
)");

    testing::internal::CaptureStdout();
    expect_output({file.get_path()}, 0, "");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "5\n7\n1.5\ntrue\nb\na5\nab7\ne\n");
}

TEST(command, print_of_null) {
    const source_file file("import \"$lib/std/console.shade\";\nstring s;\nstd::console::print_line(\"a\");\n\nstd::console::print_line(s);\n");
    const auto path = file.get_path();
    testing::internal::CaptureStdout();
    expect_output({path}, 1, path + ":5: A value that is null is used.\n");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "a\n");
}

TEST(command, print_of_a_character_that_is_not_valid) {
    //nothing checks a character behind an address. `llabs` only gives the address back as a number.
    const source_file file("import \"$lib/std/console.shade\";\n@external_c(library = \"libc\", name = \"llabs\", platform = \"macos\")\n@external_c(library = \"ucrtbase\", name = \"llabs\", platform = \"windows\")\nref func get_number(ptr u32 address) -> u64;\nu32 number = 0x110000;\nptr char c := ptr(get_number(number));\nstd::console::print_line(c);");

    testing::internal::CaptureStdout();
    expect_output({file.get_path()}, 0, "");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "\xEF\xBF\xBD\n");
}

TEST(command, library_next_to_the_source_file) {
    const auto name = "shade_command_library" + std::string(shade::get_properties(shade::current_platform).library_extension);
    const auto library = std::filesystem::temp_directory_path() / name;
    std::filesystem::copy_file(std::filesystem::path(SHADE_TEST_LIBRARY_FOLDER) / ("shade_test_library" + library.extension().string()), library, std::filesystem::copy_options::overwrite_existing);

    const source_file file("@external_c(library = \"shade_command_library\")\nref func return_i64(i64 value) -> i64;\nexit i32(return_i64(17));");
    expect_output({file.get_path()}, 17, "");

    std::filesystem::remove(library);
}

namespace {
    constexpr std::string_view circle = "struct node { owned ref node next; }\nowned ref node a := new node();\na.next := new node();\nref node last := a.next;\nlast.next <- a;\n";
}

TEST(command, blocks_that_are_left) {
    const source_file file(circle);
    const auto path = file.get_path();

    expect_output({"--debug", path}, 0, path + ":2: 1 block was not released.\n" + path + ":3: 1 block was not released.\n");
    expect_output({path}, 0, "");
}

TEST(command, several_blocks_of_one_line_are_left) {
    const source_file file("struct node { owned ref node next; }\nfunc make() -> owned ref node {\nreturn new node(); }\nowned ref node a <- make(); a.next <- make(); ref node last := a.next; last.next <- a;");
    const auto path = file.get_path();
    expect_output({"--debug", path}, 0, path + ":3: 2 blocks were not released.\n");
}

TEST(command, no_blocks_are_left) {
    const source_file file("struct node { owned ref node next; } owned ref node a := new node(); a.next := new node(); owned i32[] b := { 1, 2 };");
    expect_output({"--debug", file.get_path()}, 0, "");
}

TEST(command, blocks_after_exit_or_a_runtime_error) {
    //nothing is released then, so the blocks are not mentioned
    const source_file with_exit("owned i32[] a := { 1, 2 }; exit 0;");
    expect_output({"--debug", with_exit.get_path()}, 0, "");

    const source_file with_error("owned i32[] a := { 1, 2 };\na[2] = 1;");
    const auto path = with_error.get_path();
    expect_output({"--debug", path}, 1, path + ":2: The index is out of bounds.\n");
}

TEST(command, destructors_at_the_end) {
    const source_file file("import \"$lib/std/console.shade\";\n\ni32 zero;\nstruct part { i32 id; destructor() { std::console::print_line(id); if (id == 1) {\nzero = 1 / zero; } } }\npart a = { id = 1 }; part b = { id = 2 }; func main() { std::console::print_line(3); }");
    const auto path = file.get_path();
    testing::internal::CaptureStdout();
    expect_output({"--debug", path}, 1, path + ":5: An integer is divided by zero.\n");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "3\n2\n1\n");
}

TEST(command, exit_in_a_destructor_at_the_end) {
    const source_file file("struct part { destructor() { exit 5; } } part a; owned i32[] b := { 1, 2 };");
    const auto path = file.get_path();
    expect_output({path}, 5, "");
    expect_output({"--debug", path}, 5, "");
}

TEST(command, exit_code_of_the_program_wins) {
    //the destructor does not run then
    const source_file file("struct part { destructor() { exit 5; } } part a; func main() { exit 3; }");
    expect_output({file.get_path()}, 3, "");
}

TEST(command, error_of_the_program_is_written_once) {
    //the end of the program gives the same error again
    const source_file file("struct part { destructor() { exit 5; } } part a; i32 zero;\nfunc main() { zero = 1 / zero; }");
    const auto path = file.get_path();
    expect_output({path}, 1, path + ":2: An integer is divided by zero.\n");
    expect_output({"--debug", path}, 1, path + ":2: An integer is divided by zero.\n");
}

TEST(command, exit_with_blocks_that_are_left) {
    const source_file file(std::string(circle) + "exit 4;");
    expect_output({"--debug", file.get_path()}, 4, "");
}

TEST(command, errors_in_an_imported_file) {
    const source_folder folder;
    const auto path = folder.get("main.shade").string();
    const auto imported_path = folder.get("a.shade").string();

    folder.add("main.shade", "import \"none.shade\";");
    expect_output({path}, 1, path + ":1:8: error: The file `none.shade` cannot be found.\n");

    folder.add("main.shade", "import \"a.shade\";");
    folder.add("a.shade", "\ni32 a = b;");
    expect_output({path}, 1, imported_path + ":2:9: error: Could not parse expression. Unknown token found.\n");

    folder.add("a.shade", "i32 zero = 0;\n\nexit 1 / zero;");
    expect_output({path}, 1, imported_path + ":3: An integer is divided by zero.\n");

    folder.add("a.shade", circle);
    expect_output({"--debug", path}, 0, imported_path + ":2: 1 block was not released.\n" + imported_path + ":3: 1 block was not released.\n");
}

TEST(command, lib_folder_contains_the_standard_library) {
    const std::filesystem::path standard_library_folder = SHADE_TEST_STANDARD_LIBRARY_FOLDER;
    const auto copied_folder = shade::command_folder::get() / "lib" / "std";
    ASSERT_TRUE(std::filesystem::is_directory(copied_folder));

    for (const auto &entry : std::filesystem::recursive_directory_iterator(standard_library_folder)) {
        const auto copy = copied_folder / std::filesystem::relative(entry.path(), standard_library_folder);
        EXPECT_TRUE(std::filesystem::exists(copy)) << copy;
    }
}

TEST(command, lib_folder_is_next_to_the_command) {
    //the command of a test is the program with the tests
    const auto lib_folder = shade::command_folder::get() / "lib";
    const auto imported_file = lib_folder / "shade_command_lib_folder_test.shade";
    std::filesystem::create_directories(lib_folder);
    std::ofstream(imported_file, std::ios::binary) << "func get() -> i32 { return 42; }";

    const source_file file("import \"shade_command_lib_folder_test.shade\"; exit get();");
    expect_output({file.get_path()}, 42, "");

    const source_folder folder;
    folder.add("main.shade", "import \"$lib/shade_command_lib_folder_test.shade\"; exit get();");
    expect_output({folder.get("main.shade").string()}, 42, "");

    std::filesystem::remove(imported_file);
}
