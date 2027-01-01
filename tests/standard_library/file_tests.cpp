//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#ifdef PLATFORM_MACOS
#include <csignal>
#include <sys/resource.h>
#endif

#include <gtest/gtest.h>

#include <lib/std/native/error_codes.hpp>

#include "standard_program.hpp"

namespace errors = shade::error_codes;
using namespace std::string_literals;

namespace {
    using folder_action = std::function<void(const source_folder &folder)>;

    std::string read_file(const source_folder &folder, const std::string_view name) {
        std::ifstream file(folder.get(name), std::ios::binary);
        EXPECT_TRUE(file) << name;

        return {std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
    }

    /// The program gets the path of a file in the folder with `in_folder`.
    std::string describe_files_run(const source_folder &folder, const std::string_view statements, const bool is_debug_build) {
        const auto source = "import \"$lib/std/file.shade\";\n" + get_folder_function(folder) + std::string(statements);

        return describe_standard_run(source, is_debug_build);
    }

    /// Each build gets its own folder with `a.txt`, which contains `hello`. After the program, `check` looks at the files.
    void expect_files_run(const std::string_view statements, const std::string_view description, const folder_action &check = {}) {
        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "debug build" : "release build");
            const source_folder folder;
            folder.add("a.txt", "hello");
            EXPECT_EQ(describe_files_run(folder, statements, is_debug_build), description) << statements;

            if (check) {
                check(folder);
            }
        }
    }

    void expect_all(const std::string_view statements, const std::vector<std::string_view> &conditions, const folder_action &check = {}) {
        expect_files_run(add_conditions(statements, conditions), all_conditions_hold, check);
    }

    folder_action expect_contents(const std::string &name, const std::string &contents) {
        return [=](const source_folder &folder) { EXPECT_EQ(read_file(folder, name), contents); };
    }

    void expect_mistake(const std::string_view statements, const std::string_view text) {
        for (const bool is_debug_build : {true, false}) {
            const source_folder folder;
            folder.add("a.txt", "hello");
            const auto description = describe_files_run(folder, statements, is_debug_build);
            EXPECT_TRUE(description.starts_with("runtime error: ")) << description;
            //the host function is called there
            EXPECT_NE(description.find("file.shade:"), std::string::npos) << description;
            EXPECT_TRUE(description.ends_with(text)) << description;
        }
    }

#ifdef PLATFORM_MACOS
    /// No file can become larger than this until the end of the scope, as if the disk is full.
    class limited_file_size {
        private:
            rlimit p_previous = {};
            sig_t p_previous_handler;

        public:
            explicit limited_file_size(const rlim_t bytes) : p_previous_handler(std::signal(SIGXFSZ, SIG_IGN)) {
                getrlimit(RLIMIT_FSIZE, &p_previous);
                const rlimit limit = {.rlim_cur = bytes, .rlim_max = p_previous.rlim_max};
                setrlimit(RLIMIT_FSIZE, &limit);
            }

            ~limited_file_size() {
                setrlimit(RLIMIT_FSIZE, &p_previous);
                std::signal(SIGXFSZ, p_previous_handler);
            }

            limited_file_size(const limited_file_size &) = delete;
            limited_file_size &operator=(const limited_file_size &) = delete;
    };
#endif
}

TEST(standard_files, complete_files) {
    expect_all(R"(
std::result<string> text = std::files::read_text(in_folder("a.txt"));
std::result<owned u8[]> bytes = std::files::read_bytes(in_folder("a.txt"));
std::result written = std::files::write_text(in_folder("b.txt"), "new");
std::result replaced = std::files::write_text(in_folder("a.txt"), "hi");
owned u8[] three := { 1, 0, 255 };
std::result written_bytes = std::files::write_bytes(in_folder("c"), three);
std::result made = std::files::append_text(in_folder("d.txt"), "one");
std::result appended = std::files::append_text(in_folder("d.txt"), " two");
)", {
        "text.is_ok() && text.value == \"hello\"",
        "bytes.is_ok() && lengthof(bytes.value) == 5 && bytes.value[0] == 104 && bytes.value[4] == 111",
        "written.is_ok() && replaced.is_ok() && written_bytes.is_ok() && made.is_ok() && appended.is_ok()"
    }, [](const source_folder &folder) {
        EXPECT_EQ(read_file(folder, "a.txt"), "hi");
        EXPECT_EQ(read_file(folder, "b.txt"), "new");
        EXPECT_EQ(read_file(folder, "c"), "\1\0\xFF"s);
        EXPECT_EQ(read_file(folder, "d.txt"), "one two");
    });
}

TEST(standard_files, empty_files) {
    expect_all(R"(
std::files::write_text(in_folder("a.txt"), "");
std::files::write_bytes(in_folder("b"), u8[0]);
std::result<string> text = std::files::read_text(in_folder("a.txt"));
std::result<owned u8[]> bytes = std::files::read_bytes(in_folder("b"));
)", {
        "text.is_ok() && text.value != null && byte_length(text.value) == 0",
        "bytes.is_ok() && bytes.value !== null && lengthof(bytes.value) == 0"
    }, expect_contents("a.txt", ""));
}

TEST(standard_files, every_byte) {
    std::string every_byte;

    for (int32_t i = 0; i < 256; ++i) {
        every_byte += static_cast<char>(i);
    }

    expect_all(R"(
owned u8[] bytes := u8[256];
for (u64 i = 0; i < 256; ++i) { bytes[i] = u8(i); }
std::files::write_bytes(in_folder("b"), bytes);
std::result<owned u8[]> read = std::files::read_bytes(in_folder("b"));
bool is_same = lengthof(read.value) == 256;
for (u64 i = 0; i < lengthof(read.value); ++i) { if (read.value[i] != bytes[i]) { is_same = false; } }
)", {"is_same"}, expect_contents("b", every_byte));
}

TEST(standard_files, new_lines_do_not_change) {
    expect_all(R"(
std::files::write_text(in_folder("b.txt"), "a\r\nb\nc\r");
)", {"std::files::read_text(in_folder(\"b.txt\")).value == \"a\\r\\nb\\nc\\r\""}, expect_contents("b.txt", "a\r\nb\nc\r"));
}

TEST(standard_files, text_that_is_not_valid) {
    expect_all(R"(
owned u8[] bytes := { 97, 255, 98 };
std::files::write_bytes(in_folder("b.txt"), bytes);
std::files::file file;
file.open(in_folder("b.txt"));
)", {
        "std::files::read_text(in_folder(\"b.txt\")).value == \"a\\u{FFFD}b\"",
        "file.read_line().value == \"a\\u{FFFD}b\""
    });
}

TEST(standard_files, large_file) {
    //larger than every buffer
    expect_all(R"(
owned u8[] bytes := u8[300000];
for (u64 i = 0; i < lengthof(bytes); ++i) { bytes[i] = u8(i % 251); }
std::files::write_bytes(in_folder("b"), bytes);
std::result<owned u8[]> read = std::files::read_bytes(in_folder("b"));
bool is_same = lengthof(read.value) == lengthof(bytes);
for (u64 i = 0; i < lengthof(read.value); ++i) { if (read.value[i] != bytes[i]) { is_same = false; } }
)", {"is_same"});
}

TEST(standard_files, path_with_other_characters) {
    expect_all("std::result written = std::files::write_text(in_folder(\"h\\u{E9} \\u{1F600}.txt\"), \"x\");", {
        "written.is_ok()",
        "std::files::read_text(in_folder(\"h\\u{E9} \\u{1F600}.txt\")).value == \"x\""
    }, [](const source_folder &folder) { EXPECT_TRUE(std::filesystem::exists(folder.get("") / std::filesystem::path(u8"h\u00E9 \U0001F600.txt"))); });
}

TEST(standard_files, mode_read) {
    expect_all(R"(
std::result<std::files::file> opened = std::files::open(in_folder("a.txt"));
std::result<std::files::file> missing = std::files::open(in_folder("b.txt"), std::files::open_mode::read);
std::files::file file <- opened.value;
)", {
        "opened.is_ok() && file.is_open() && !opened.value.is_open()",
        "file.read_line().value == \"hello\"",
        "missing.error_code == std::files::errors::not_found && !missing.value.is_open()"
    }, [](const source_folder &folder) { EXPECT_FALSE(std::filesystem::exists(folder.get("b.txt"))); });
}

TEST(standard_files, mode_write) {
    expect_all(R"(
std::files::file existing;
std::files::file missing;
std::result first = existing.open(in_folder("a.txt"), std::files::open_mode::write);
std::result second = missing.open(in_folder("b.txt"), std::files::open_mode::write);
existing.write("x");
missing.write("y");
)", {"first.is_ok() && second.is_ok()"}, [](const source_folder &folder) {
        EXPECT_EQ(read_file(folder, "a.txt"), "x");
        EXPECT_EQ(read_file(folder, "b.txt"), "y");
    });
}

TEST(standard_files, mode_append) {
    //also after a seek, each write is at the end
    expect_all(R"(
std::files::file existing;
std::files::file missing;
std::result first = existing.open(in_folder("a.txt"), std::files::open_mode::append);
std::result second = missing.open(in_folder("b.txt"), std::files::open_mode::append);
u64 position = existing.position().value;
existing.write(" a");
existing.seek(0);
existing.write(" b");
missing.write("y");
)", {
        "first.is_ok() && second.is_ok()",
        "position == 5",
        "existing.position().value == 9 && existing.size().value == 9"
    }, [](const source_folder &folder) {
        EXPECT_EQ(read_file(folder, "a.txt"), "hello a b");
        EXPECT_EQ(read_file(folder, "b.txt"), "y");
    });
}

TEST(standard_files, mode_update) {
    expect_all(R"(
std::files::file file;
std::result first = file.open(in_folder("a.txt"), std::files::open_mode::update);
std::result missing = std::files::file().open(in_folder("b.txt"), std::files::open_mode::update);
u8[2] two;
u64 count = file.read(two).value;
file.write("LL");
std::result<string> rest = file.read_line();
file.write("!");
file.seek(0);
)", {
        "first.is_ok() && missing.error_code == std::files::errors::not_found",
        "count == 2 && two[0] == 104 && two[1] == 101",
        "rest.value == \"o\"",
        "file.read_line().value == \"heLLo!\""
    }, expect_contents("a.txt", "heLLo!"));
}

TEST(standard_files, mode_create) {
    expect_all(R"(
std::files::file file;
std::result existing = file.open(in_folder("a.txt"), std::files::open_mode::create);
std::result first = file.open(in_folder("b.txt"), std::files::open_mode::create);
file.write("new");
)", {
        "existing.error_code == std::files::errors::already_exists",
        "first.is_ok()"
    }, [](const source_folder &folder) {
        EXPECT_EQ(read_file(folder, "a.txt"), "hello");
        EXPECT_EQ(read_file(folder, "b.txt"), "new");
    });
    expect_mistake("std::files::file file; file.open(in_folder(\"c.txt\"), std::files::open_mode::create); file.read_line();", "The file is not open for reading.");
}

TEST(standard_files, read) {
    expect_all(R"(
std::files::file file;
file.open(in_folder("a.txt"));
u8[3] buffer;
std::result<u64> first = file.read(buffer);
u8 first_byte = buffer[0];
std::result<u64> second = file.read(buffer);
u8 second_byte = buffer[0];
std::result<u64> third = file.read(buffer);
std::result<u64> nothing = file.read(u8[0]);
)", {
        "first.is_ok() && first.value == 3 && first_byte == 104",
        "second.is_ok() && second.value == 2 && second_byte == 108",
        "third.is_ok() && third.value == 0",
        "nothing.is_ok() && nothing.value == 0"
    });
}

TEST(standard_files, read_line) {
    expect_all(R"(
std::files::write_text(in_folder("b.txt"), "one\r\n\ntwo\rthree\n\rlast\r");
std::files::file file;
file.open(in_folder("b.txt"));
)", {
        "file.read_line().value == \"one\"",
        "file.read_line().value == \"\"",
        "file.read_line().value == \"two\\rthree\"",
        //without a new line, the `\r` belongs to the text
        "file.read_line().value == \"\\rlast\\r\"",
        "file.read_line().value == null",
        "file.read_line().is_ok()",
        "file.seek(0).is_ok() && file.read_line().value == \"one\""
    });
}

TEST(standard_files, seek) {
    expect_all(R"(
std::files::file file;
file.open(in_folder("a.txt"));
)", {
        "file.position().value == 0 && file.size().value == 5",
        "file.seek(1).is_ok() && file.position().value == 1",
        "file.seek(2, std::files::seek_origin::current).is_ok() && file.position().value == 3",
        "file.seek(-1, std::files::seek_origin::current).is_ok() && file.position().value == 2",
        "file.size().value == 5 && file.position().value == 2",
        "file.read_line().value == \"llo\" && file.position().value == 5",
        "file.seek(-4, std::files::seek_origin::end).is_ok() && file.read_line().value == \"ello\"",
        "file.seek(-5, std::files::seek_origin::end).is_ok() && file.position().value == 0",
        "file.seek(1).is_ok()",
        "file.seek(-1).error_code == std::files::errors::invalid_position",
        "file.seek(-2, std::files::seek_origin::current).error_code == std::files::errors::invalid_position",
        "file.seek(-6, std::files::seek_origin::end).error_code == std::files::errors::invalid_position",
        "file.seek(-9223372036854775808, std::files::seek_origin::end).error_code == std::files::errors::invalid_position",
        "!file.seek(9223372036854775807, std::files::seek_origin::end).is_ok()",
        "file.seek(-1).error_text == \"The position is before the start of the file.\"",
        //the position does not change after a failure
        "file.position().value == 1",
        //after the end, there is nothing to read
        "file.seek(10).is_ok() && file.read_line().value == null && file.size().value == 5"
    });
}

TEST(standard_files, size_and_flush) {
    //`read_text` opens the file a second time, so it only sees what the operating system has
    expect_all(R"(
std::files::file file;
file.open(in_folder("b.txt"), std::files::open_mode::write);
file.write("abc");
u64 size = file.size().value;
u64 position = file.position().value;
file.write("de");
std::result flushed = file.flush();
string seen = std::files::read_text(in_folder("b.txt")).value;
std::files::file reading;
reading.open(in_folder("a.txt"));
)", {
        "size == 3 && position == 3",
        "flushed.is_ok() && seen == \"abcde\"",
        "reading.flush().is_ok() && reading.read_line().value == \"hello\""
    });
}

TEST(standard_files, write_bytes) {
    expect_all(R"(
std::files::file file;
file.open(in_folder("b"), std::files::open_mode::write);
owned u8[] bytes := { 1, 0, 2 };
std::result written = file.write(bytes);
std::result nothing = file.write(u8[0]);
std::result text = file.write("h\u{E9}");
)", {"written.is_ok() && nothing.is_ok() && text.is_ok()"}, expect_contents("b", "\1\0\2h\xC3\xA9"s));
}

TEST(standard_files, close_and_open_again) {
    expect_all(R"(
std::files::file file;
std::result never_opened = file.close();
file.open(in_folder("b.txt"), std::files::open_mode::write);
file.write("first");
std::result opened = file.open(in_folder("a.txt"));
string first = std::files::read_text(in_folder("b.txt")).value;
string line = file.read_line().value;
std::result closed = file.close();
bool is_open = file.is_open();
std::result closed_again = file.close();
std::result missing = file.open(in_folder("c.txt"));
)", {
        "never_opened.is_ok() && opened.is_ok() && closed.is_ok() && closed_again.is_ok()",
        "first == \"first\" && line == \"hello\" && !is_open",
        "!missing.is_ok() && !file.is_open()"
    });
}

TEST(standard_files, destructor) {
    expect_all(R"(
func write(string name) {
    std::files::file file;
    file.open(in_folder(name), std::files::open_mode::write);
    file.write(name);
}

func pass_on(string name) -> std::files::file {
    std::files::file file;
    file.open(in_folder(name), std::files::open_mode::write);
    file.write("1");
    return file;
}

write("b.txt");
std::files::file file <- pass_on("c.txt");
std::result still_open = file.write("2");
file.close();
)", {
        "std::files::read_text(in_folder(\"b.txt\")).value == \"b.txt\"",
        "still_open.is_ok() && std::files::read_text(in_folder(\"c.txt\")).value == \"12\""
    });
}

TEST(standard_files, still_open_at_the_end) {
    const std::string start = "std::files::file file;\nfile.open(in_folder(\"b.txt\"), std::files::open_mode::write);\nfile.write(\"waiting\");\n";
    const auto check = expect_contents("b.txt", "waiting");
    expect_files_run(start, "exit code 0", check);
    expect_files_run(start + "exit 3;", "exit code 3", check);
    expect_files_run(start + "i32 zero = 0;\nexit 1 / zero;", "runtime error: main.shade:7: An integer is divided by zero.", check);
}

TEST(standard_files, several_files) {
    expect_all(R"(
owned std::files::file[] files := std::files::file[100];
bool all_opened = true;

for (i32 i = 0; i < 100; ++i) {
    if (!files[i].open(in_folder("f" + i), std::files::open_mode::write).is_ok()) { all_opened = false; }
}

for (i32 i = 0; i < 100; ++i) { files[i].write("" + i); }
for (i32 i = 0; i < 100; ++i) { files[i].close(); }
)", {"all_opened", "std::files::read_text(in_folder(\"f0\")).value == \"0\"", "std::files::read_text(in_folder(\"f99\")).value == \"99\""});
}

TEST(standard_files, errors) {
    expect_all(R"(
std::result<string> missing = std::files::read_text(in_folder("b.txt"));
std::result<owned u8[]> missing_bytes = std::files::read_bytes(in_folder("b.txt"));
std::result no_folder = std::files::write_text(in_folder("none/b.txt"), "");
std::result<string> in_file = std::files::read_text(in_folder("a.txt/b.txt"));
std::result<string> folder = std::files::read_text(in_folder(""));
std::result written_folder = std::files::write_text(in_folder(""), "");
std::result<std::files::file> opened_folder = std::files::open(in_folder(""));
std::result<string> with_zero = std::files::read_text("a\0b");
std::result<string> without_name = std::files::read_text("");
)", {
        "missing.error_code == std::files::errors::not_found && missing.value == null",
        "missing.error_text == \"The file `\" + in_folder(\"b.txt\") + \"` does not exist.\"",
        "missing_bytes.error_code == std::files::errors::not_found && missing_bytes.value :== null",
        "no_folder.error_code == std::files::errors::not_found",
        "in_file.error_code == std::files::errors::not_a_folder || in_file.error_code == std::files::errors::not_found",
        "folder.error_code == std::files::errors::is_a_folder",
        "folder.error_text == \"The path `\" + in_folder(\"\") + \"` leads to a folder.\"",
        "written_folder.error_code == std::files::errors::is_a_folder",
        "opened_folder.error_code == std::files::errors::is_a_folder",
        "with_zero.error_code == std::files::errors::invalid_path",
        "without_name.error_code == std::files::errors::not_found"
    });
}

TEST(standard_files, mistakes) {
    const std::string closed = "std::files::file file;\n";

    for (const std::string call : {"read(u8[1])", "read_line()", "write(\"a\")", "write(u8[1])", "seek(0)", "position()", "size()", "flush()"}) {
        SCOPED_TRACE(call);
        expect_mistake(closed + "file." + call + ";", "The file is closed.");
    }

    for (const std::string mode : {"write", "append"}) {
        const auto opened = closed + "file.open(in_folder(\"b.txt\"), std::files::open_mode::" + mode + ");\n";
        expect_mistake(opened + "file.read(u8[1]);", "The file is not open for reading.");
        expect_mistake(opened + "file.read_line();", "The file is not open for reading.");
    }

    const auto opened = closed + "file.open(in_folder(\"a.txt\"));\n";
    expect_mistake(opened + "file.write(\"a\");", "The file is not open for writing.");
    expect_mistake(opened + "file.write(u8[1]);", "The file is not open for writing.");

    constexpr std::string_view is_null = "A value that is null is used.";
    expect_mistake("std::files::read_text(null);", is_null);
    expect_mistake("std::files::write_text(in_folder(\"b.txt\"), null);", is_null);
    expect_mistake(opened + "u8[] buffer; file.read(buffer);", is_null);
}

TEST(standard_files, error_codes) {
    const auto expect_code = [](const std::string &name, const uint32_t code) {
        expect_standard_run("import \"$lib/std/file.shade\";\nexit i32(std::files::errors::" + name + ");", "exit code " + std::to_string(code));
    };

    expect_code("other", errors::other);
    expect_code("not_found", errors::not_found);
    expect_code("access_denied", errors::access_denied);
    expect_code("already_exists", errors::already_exists);
    expect_code("not_a_folder", errors::not_a_folder);
    expect_code("is_a_folder", errors::is_a_folder);
    expect_code("no_space", errors::no_space);
    expect_code("too_many_open_files", errors::too_many_open_files);
    expect_code("in_use", errors::in_use);
    expect_code("invalid_path", errors::invalid_path);
    expect_code("invalid_position", errors::files::invalid_position);
}

#ifdef PLATFORM_MACOS
TEST(standard_files, reasons_of_macos) {
    expect_all(R"(
std::result<string> in_file = std::files::read_text(in_folder("a.txt/b.txt"));
string long_name = "";
for (i32 i = 0; i < 300; ++i) { long_name = long_name + "a"; }
std::result<string> too_long = std::files::read_text(in_folder(long_name));
std::result denied = std::files::write_text("/System/shade.txt", "");
std::result<string> device = std::files::read_text("/dev/null");
)", {
        "in_file.error_code == std::files::errors::not_a_folder",
        "too_long.error_code == std::files::errors::invalid_path",
        "denied.error_code == std::files::errors::access_denied",
        "device.is_ok() && device.value == \"\""
    });
}

TEST(standard_files, writing_fails) {
    for (const bool is_debug_build : {true, false}) {
        const source_folder folder;
        folder.add("a.txt", "hello");
        std::string description;

        {
            const limited_file_size limit(10);
            description = describe_files_run(folder, add_conditions(R"(
string text = "more than ten bytes";
std::files::file file;
file.open(in_folder("b.txt"), std::files::open_mode::write);
std::result written = file.write(text);
std::result flushed = file.flush();
std::result closed = file.close();
bool is_open = file.is_open();
std::result complete = std::files::write_text(in_folder("c.txt"), text);

// the last bytes of the old file are lost, so the new one is not opened
file.open(in_folder("d.txt"), std::files::open_mode::write);
file.write(text);
std::result replaced = file.open(in_folder("e.txt"), std::files::open_mode::write);
)", {
                "written.is_ok()",
                "flushed.error_code == std::files::errors::other",
                "flushed.error_text == \"The file `\" + in_folder(\"b.txt\") + \"` cannot be written: File too large.\"",
                "!closed.is_ok() && !is_open",
                "complete.error_code == std::files::errors::other",
                "!replaced.is_ok() && !file.is_open()"
            }), is_debug_build);
        }

        EXPECT_EQ(description, all_conditions_hold);
        EXPECT_FALSE(std::filesystem::exists(folder.get("e.txt")));
    }
}
#endif
