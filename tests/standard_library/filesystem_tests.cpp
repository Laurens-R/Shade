//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifdef PLATFORM_MACOS
#include <sys/stat.h>
#endif

#include <gtest/gtest.h>

#include <lib/std/native/error_codes.hpp>

#include "standard_program.hpp"

namespace errors = shade::error_codes;

namespace {
    using folder_action = std::function<void(const source_folder &folder)>;

    std::string read_file(const source_folder &folder, const std::string_view name) {
        std::ifstream file(folder.get(name), std::ios::binary);
        EXPECT_TRUE(file) << name;

        return {std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
    }

    bool exists(const source_folder &folder, const std::string_view name) {
        //a link that leads to nothing also counts
        return std::filesystem::exists(std::filesystem::symlink_status(folder.get(name)));
    }

    std::string describe_folder_run(const source_folder &folder, const std::string_view statements, const bool is_debug_build) {
        return describe_standard_run("import \"$lib/std/filesystem.shade\";\n" + get_folder_function(folder) + std::string(statements), is_debug_build);
    }

    /// Each build gets its own folder with `a.txt`, `d/one.txt` and `d/e/two.txt`, to which `prepare` can add more. After the program, `check` looks at it.
    void expect_prepared(const folder_action &prepare, const std::string_view statements, const std::vector<std::string_view> &conditions, const folder_action &check = {}) {
        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "debug build" : "release build");
            const source_folder folder;
            folder.add("a.txt", "hello");
            folder.add("d/one.txt", "1");
            folder.add("d/e/two.txt", "2");

            if (prepare) {
                prepare(folder);
            }

            EXPECT_EQ(describe_folder_run(folder, add_conditions(statements, conditions), is_debug_build), all_conditions_hold) << statements;

            if (check) {
                check(folder);
            }
        }
    }

    void expect_all(const std::string_view statements, const std::vector<std::string_view> &conditions, const folder_action &check = {}) {
        expect_prepared({}, statements, conditions, check);
    }

    /// Windows only allows links in its developer mode.
    bool can_make_links() {
        const source_folder folder;
        std::error_code error;
        std::filesystem::create_directory_symlink(folder.get(""), folder.get("link"), error);

        return !error;
    }

    void add_link(const source_folder &folder, const std::string_view name, const std::string_view target) {
        std::filesystem::create_directory_symlink(target, folder.get(name));
    }
}

TEST(standard_filesystem, paths) {
    expect_all("", {
        "std::filesystem::join(\"a/b\", \"c.txt\") == \"a/b/c.txt\"",
        "std::filesystem::join(\"a/b/\", \"c.txt\") == \"a/b/c.txt\"",
        "std::filesystem::join(\"\", \"c.txt\") == \"c.txt\"",
        "std::filesystem::join(\"h\\u{E9}\", \"\\u{1F600}\") == \"h\\u{E9}/\\u{1F600}\"",
        "std::filesystem::parent(\"a/b/c.txt\") == \"a/b\"",
        "std::filesystem::parent(\"a/b/\") == \"a\"",
        "std::filesystem::parent(\"a/b//\") == \"a\"",
        "std::filesystem::parent(\"/a\") == \"/\"",
        "std::filesystem::parent(\"/\") == \"\"",
        "std::filesystem::parent(\"a\") == \"\"",
        "std::filesystem::parent(\"a/\") == \"\"",
        "std::filesystem::parent(\"\") == \"\"",
        "std::filesystem::file_name(\"a/b/c.txt\") == \"c.txt\"",
        "std::filesystem::file_name(\"a/b/\") == \"b\"",
        "std::filesystem::file_name(\"/\") == \"\"",
        "std::filesystem::file_name(\"\") == \"\"",
        "std::filesystem::extension(\"a/b/c.txt\") == \".txt\"",
        "std::filesystem::extension(\"c.tar.gz\") == \".gz\"",
        "std::filesystem::extension(\"a.b/c\") == \"\"",
        "std::filesystem::extension(\"a.b/\") == \".b\"",
        "std::filesystem::extension(\".c\") == \"\""
    });
}

TEST(standard_filesystem, absolute_paths) {
    const auto current = std::filesystem::current_path().generic_string();
    expect_all("string current = \"" + current + "\";\n" + R"(
std::result<string> temporary = std::filesystem::get_temporary_folder();
)", {
        "std::filesystem::get_current_folder().value == current",
        "std::filesystem::absolute(\"none/../x/./y\").value == current + \"/x/y\"",
        "std::filesystem::absolute(in_folder(\"none\")).value == in_folder(\"none\")",
        "std::filesystem::absolute(\"\").error_code == std::filesystem::errors::not_found",
        "std::filesystem::join(\"a\", in_folder(\"b\")) == in_folder(\"b\")",
        "temporary.is_ok() && std::filesystem::get_info(temporary.value).value.kind == std::filesystem::file_kind::folder"
    });
}

TEST(standard_filesystem, information) {
    expect_all(R"(
std::result<std::filesystem::file_info> file = std::filesystem::get_info(in_folder("a.txt"));
std::result<std::filesystem::file_info> folder = std::filesystem::get_info(in_folder("d"));
std::result<std::filesystem::file_info> missing = std::filesystem::get_info(in_folder("none"));
f64 age = std::time::subtract(std::time::get_timestamp(), file.value.changed).in_hours();
)", {
        "std::filesystem::exists(in_folder(\"a.txt\")) && std::filesystem::exists(in_folder(\"d\")) && std::filesystem::exists(in_folder(\"d/\"))",
        "!std::filesystem::exists(in_folder(\"none\")) && !std::filesystem::exists(in_folder(\"a.txt/none\")) && !std::filesystem::exists(\"\") && !std::filesystem::exists(\"a\\0b\")",
        "file.is_ok() && file.value.kind == std::filesystem::file_kind::file && file.value.size == 5",
        "age > -1.0 && age < 1.0",
        "folder.is_ok() && folder.value.kind == std::filesystem::file_kind::folder && folder.value.size == 0",
        "missing.error_code == std::filesystem::errors::not_found",
        "missing.error_text == \"The path `\" + in_folder(\"none\") + \"` does not exist.\""
    });
}

TEST(standard_filesystem, list) {
    const auto add_names = [](const source_folder &folder) {
        folder.add("d/B.txt", "");
        folder.add("d/h\xC3\xA9.txt", "");
    };
    expect_prepared(add_names, R"(
func describe(string folder, bool includes_subfolders) -> string {
    std::result<owned string[]> found = std::filesystem::list(folder, includes_subfolders);
    string text = "";
    foreach (string path in found.value) { text = text + path + "|"; }
    return text;
}

string d = in_folder("d");
std::filesystem::create_folder(in_folder("empty"));
std::result<owned string[]> empty = std::filesystem::list(in_folder("empty"));
)", {
        "describe(d, false) == d + \"/B.txt|\" + d + \"/e|\" + d + \"/h\\u{E9}.txt|\" + d + \"/one.txt|\"",
        "describe(d, true) == d + \"/B.txt|\" + d + \"/e|\" + d + \"/e/two.txt|\" + d + \"/h\\u{E9}.txt|\" + d + \"/one.txt|\"",
        "describe(d + \"/\", false) == describe(d, false)",
        "empty.is_ok() && empty.value !== null && lengthof(empty.value) == 0",
        "std::filesystem::list(in_folder(\"none\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::list(in_folder(\"none\"), true).error_code == std::filesystem::errors::not_found",
        "std::filesystem::list(in_folder(\"a.txt\")).error_code == std::filesystem::errors::not_a_folder",
        "std::filesystem::list(\"\").error_code == std::filesystem::errors::not_found"
    });
}

TEST(standard_filesystem, create_folder) {
    expect_all("", {
        "std::filesystem::create_folder(in_folder(\"x/y/z\")).is_ok()",
        "std::filesystem::create_folder(in_folder(\"x/y/z\")).is_ok()",
        "std::filesystem::create_folder(in_folder(\"v/w/\")).is_ok()",
        "std::filesystem::create_folder(in_folder(\"a.txt\")).error_code == std::filesystem::errors::already_exists",
        "!std::filesystem::create_folder(in_folder(\"a.txt/b\")).is_ok()",
        "std::filesystem::create_folder(\"\").error_code == std::filesystem::errors::not_found"
    }, [](const source_folder &folder) {
        EXPECT_TRUE(std::filesystem::is_directory(folder.get("x/y/z")));
        EXPECT_TRUE(std::filesystem::is_directory(folder.get("v/w")));
        EXPECT_EQ(read_file(folder, "a.txt"), "hello");
    });
}

TEST(standard_filesystem, copy_file) {
    expect_all("", {
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"b.txt\")).is_ok()",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"d/one.txt\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"d/e/two.txt\"), true).is_ok()",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"d\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"d\"), true).error_code == std::filesystem::errors::is_a_folder",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"a.txt\"), true).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::copy(in_folder(\"none\"), in_folder(\"c.txt\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"none/c.txt\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::copy(in_folder(\"a.txt\"), \"\").error_code == std::filesystem::errors::not_found"
    }, [](const source_folder &folder) {
        EXPECT_EQ(read_file(folder, "a.txt"), "hello");
        EXPECT_EQ(read_file(folder, "b.txt"), "hello");
        EXPECT_EQ(read_file(folder, "d/one.txt"), "1");
        EXPECT_EQ(read_file(folder, "d/e/two.txt"), "hello");
    });
}

TEST(standard_filesystem, copy_folder) {
    const auto add_target = [](const source_folder &folder) {
        folder.add("t/one.txt", "old");
        folder.add("t/own.txt", "own");
    };
    expect_prepared(add_target, "", {
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"new\")).is_ok()",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"t\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"t\"), true).is_ok()",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"a.txt\"), true).error_code == std::filesystem::errors::not_a_folder",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"d\"), true).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"d/new\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"d/e\"), true).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"d/none/new\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"d\"), in_folder(\"d/../dd\")).is_ok()"
    }, [](const source_folder &folder) {
        for (const std::string name : {"new", "t", "dd", "d"}) {
            EXPECT_EQ(read_file(folder, name + "/one.txt"), "1");
            EXPECT_EQ(read_file(folder, name + "/e/two.txt"), "2");
        }

        EXPECT_EQ(read_file(folder, "t/own.txt"), "own");
        EXPECT_FALSE(exists(folder, "d/new"));
        EXPECT_FALSE(exists(folder, "d/none"));
        EXPECT_FALSE(exists(folder, "d/e/one.txt"));
    });
}

TEST(standard_filesystem, move) {
    const auto add_more = [](const source_folder &folder) {
        folder.add("b.txt", "b");
        folder.add("c.txt", "c");
        folder.add("full/x.txt", "x");
        std::filesystem::create_directory(folder.get("empty"));
    };
    expect_prepared(add_more, "", {
        "std::filesystem::move(in_folder(\"a.txt\"), in_folder(\"b.txt\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::move(in_folder(\"a.txt\"), in_folder(\"b.txt\"), true).is_ok()",
        "std::filesystem::move(in_folder(\"c.txt\"), in_folder(\"d/c2.txt\")).is_ok()",
        "std::filesystem::move(in_folder(\"c.txt\"), in_folder(\"e.txt\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::move(in_folder(\"b.txt\"), in_folder(\"none/b.txt\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::move(in_folder(\"b.txt\"), in_folder(\"empty\"), true).error_code == std::filesystem::errors::is_a_folder",
        "std::filesystem::move(in_folder(\"full\"), in_folder(\"empty\"), true).error_code == std::filesystem::errors::is_a_folder",
        "std::filesystem::move(in_folder(\"full\"), in_folder(\"b.txt\"), true).error_code == std::filesystem::errors::not_a_folder",
        "std::filesystem::move(in_folder(\"d\"), in_folder(\"d/e/d\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::move(in_folder(\"d/\"), in_folder(\"moved/\")).is_ok()",
        "std::filesystem::move(in_folder(\"b.txt\"), in_folder(\"b.txt\")).is_ok()"
    }, [](const source_folder &folder) {
        EXPECT_FALSE(exists(folder, "a.txt"));
        EXPECT_FALSE(exists(folder, "c.txt"));
        EXPECT_FALSE(exists(folder, "d"));
        EXPECT_EQ(read_file(folder, "b.txt"), "hello");
        EXPECT_EQ(read_file(folder, "moved/c2.txt"), "c");
        EXPECT_EQ(read_file(folder, "moved/e/two.txt"), "2");
        EXPECT_EQ(read_file(folder, "full/x.txt"), "x");
        EXPECT_TRUE(exists(folder, "empty"));
    });
}

TEST(standard_filesystem, move_to_other_capitals) {
    //on a disk that sees the difference, this is an ordinary move
    expect_all("", {
        "std::filesystem::move(in_folder(\"a.txt\"), in_folder(\"A.txt\")).is_ok()",
        "std::filesystem::move(in_folder(\"d\"), in_folder(\"D\")).is_ok()"
    }, [](const source_folder &folder) {
        std::vector<std::string> names;

        for (const auto &entry : std::filesystem::directory_iterator(folder.get(""))) {
            names.push_back(entry.path().filename().string());
        }

        std::ranges::sort(names);
        EXPECT_EQ(names, (std::vector<std::string>{"A.txt", "D"}));
        EXPECT_EQ(read_file(folder, "A.txt"), "hello");
        EXPECT_EQ(read_file(folder, "D/e/two.txt"), "2");
    });
}

TEST(standard_filesystem, move_to_a_second_name) {
    //both names belong to the same file, but they are not the same name
    const auto add_name = [](const source_folder &folder) { std::filesystem::create_hard_link(folder.get("a.txt"), folder.get("b.txt")); };
    expect_prepared(add_name, "", {"std::filesystem::move(in_folder(\"a.txt\"), in_folder(\"b.txt\")).error_code == std::filesystem::errors::already_exists"});
}

TEST(standard_filesystem, remove) {
    expect_all("", {
        "std::filesystem::remove(in_folder(\"a.txt\")).is_ok()",
        "std::filesystem::remove(in_folder(\"a.txt\")).error_code == std::filesystem::errors::not_found",
        "std::filesystem::remove(in_folder(\"d\")).error_code == std::filesystem::errors::folder_not_empty",
        "std::filesystem::remove(in_folder(\"d/e/two.txt\")).is_ok()",
        "std::filesystem::remove(in_folder(\"d/e/\")).is_ok()",
        "std::filesystem::remove(\"\").error_code == std::filesystem::errors::not_found"
    }, [](const source_folder &folder) {
        EXPECT_FALSE(exists(folder, "a.txt"));
        EXPECT_FALSE(exists(folder, "d/e"));
        EXPECT_TRUE(exists(folder, "d/one.txt"));
    });
}

TEST(standard_filesystem, remove_all) {
    const auto add_other = [](const source_folder &folder) { folder.add("keep/x.txt", "x"); };
    expect_prepared(add_other, "", {
        "std::filesystem::remove_all(in_folder(\"d\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"d\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"a.txt\")).is_ok()",
        //not the current folder
        "std::filesystem::remove_all(\"\").error_code == std::filesystem::errors::not_found",
        "std::filesystem::remove_all(\"a\\0b\").error_code == std::filesystem::errors::invalid_path"
    }, [](const source_folder &folder) {
        EXPECT_FALSE(exists(folder, "d"));
        EXPECT_FALSE(exists(folder, "a.txt"));
        EXPECT_TRUE(exists(folder, "keep/x.txt"));
    });
}

TEST(standard_filesystem, path_with_other_characters) {
    expect_all("string name = in_folder(\"h\\u{E9} \\u{1F600}\");", {
        "std::filesystem::create_folder(name).is_ok()",
        "std::filesystem::copy(in_folder(\"a.txt\"), name + \"/\\u{20AC}\").is_ok()",
        "std::filesystem::list(name).value[0] == name + \"/\\u{20AC}\"",
        "std::filesystem::move(name, name + \"2\").is_ok() && std::filesystem::exists(name + \"2/\\u{20AC}\")"
    });
}

TEST(standard_filesystem, null) {
    const source_folder folder;

    for (const std::string call : {"exists(null)", "get_info(null)", "list(null)", "join(null, \"a\")", "parent(null)", "copy(in_folder(\"\"), null)", "remove_all(null)"}) {
        const auto description = describe_folder_run(folder, "std::filesystem::" + call + ";", false);
        EXPECT_TRUE(description.starts_with("runtime error: ") && description.ends_with("A value that is null is used.")) << call << ": " << description;
    }
}

TEST(standard_filesystem, links) {
    if (!can_make_links()) {
        GTEST_SKIP() << "This computer does not allow links.";
    }

    const auto add_links = [](const source_folder &folder) {
        add_link(folder, "to_folder", "d");
        add_link(folder, "to_file", "a.txt");
        add_link(folder, "to_nothing", "none");
    };
    expect_prepared(add_links, R"(
std::result<owned string[]> inside = std::filesystem::list(in_folder("to_folder"));
std::result<owned string[]> around = std::filesystem::list(in_folder("."), true);
bool looks_behind_link = false;
foreach (string path in around.value) { if (path == in_folder("./to_folder/one.txt")) { looks_behind_link = true; } }
)", {
        "std::filesystem::exists(in_folder(\"to_folder\")) && std::filesystem::exists(in_folder(\"to_file\")) && !std::filesystem::exists(in_folder(\"to_nothing\"))",
        "std::filesystem::get_info(in_folder(\"to_folder\")).value.kind == std::filesystem::file_kind::folder",
        "std::filesystem::get_info(in_folder(\"to_file\")).value.size == 5",
        "std::filesystem::get_info(in_folder(\"to_nothing\")).error_code == std::filesystem::errors::not_found",
        "lengthof(inside.value) == 2 && around.is_ok() && !looks_behind_link",
        //the contents are copied, and not the link
        "std::filesystem::copy(in_folder(\"to_file\"), in_folder(\"b.txt\")).is_ok()",
        "std::filesystem::copy(in_folder(\"to_folder\"), in_folder(\"b\")).is_ok()",
        "std::filesystem::copy(in_folder(\"a.txt\"), in_folder(\"to_nothing\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::move(in_folder(\"a.txt\"), in_folder(\"to_file\")).error_code == std::filesystem::errors::already_exists",
        "std::filesystem::move(in_folder(\"to_file\"), in_folder(\"moved\")).is_ok()"
    }, [](const source_folder &folder) {
        EXPECT_FALSE(std::filesystem::is_symlink(folder.get("b.txt")));
        EXPECT_FALSE(std::filesystem::is_symlink(folder.get("b")));
        EXPECT_EQ(read_file(folder, "b/e/two.txt"), "2");
        EXPECT_TRUE(std::filesystem::is_symlink(folder.get("moved")));
        EXPECT_EQ(read_file(folder, "a.txt"), "hello");
    });
}

TEST(standard_filesystem, removing_links) {
    if (!can_make_links()) {
        GTEST_SKIP() << "This computer does not allow links.";
    }

    const auto add_links = [](const source_folder &folder) {
        for (const auto *const name : {"l1", "l2", "l3", "l4", "l5", "x/inside"}) {
            folder.add("x/file.txt", "x");
            add_link(folder, name, folder.get("d").string());
        }

        add_link(folder, "to_nothing", "none");
    };
    //the operating system sees a path with a `/` at the end as the folder behind the link
    expect_prepared(add_links, "", {
        "std::filesystem::remove(in_folder(\"l1\")).is_ok()",
        "std::filesystem::remove(in_folder(\"l2/\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"l3\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"l4/\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"l5/./\")).is_ok()",
        "std::filesystem::remove_all(in_folder(\"x\")).is_ok()",
        "std::filesystem::remove(in_folder(\"to_nothing\")).is_ok()"
    }, [](const source_folder &folder) {
        for (const auto *const name : {"l1", "l2", "l3", "l4", "l5", "x", "to_nothing"}) {
            EXPECT_FALSE(exists(folder, name)) << name;
        }

        EXPECT_EQ(read_file(folder, "d/one.txt"), "1");
        EXPECT_EQ(read_file(folder, "d/e/two.txt"), "2");
    });
}

TEST(standard_filesystem, links_without_an_end) {
    if (!can_make_links()) {
        GTEST_SKIP() << "This computer does not allow links.";
    }

    const auto add_links = [](const source_folder &folder) {
        folder.add("self/a.txt", "");
        add_link(folder, "self/loop", ".");
        folder.add("around/in/a.txt", "");
        add_link(folder, "around/in/loop", "../..");
        //each of these leads to the other
        folder.add("first/a.txt", "");
        folder.add("second/a.txt", "");
        add_link(folder, "first/to_second", "../second");
        add_link(folder, "second/to_first", "../first");
        //the copy would be inside the folder that is copied
        folder.add("source/a.txt", "");
        folder.add("target/a.txt", "");
        add_link(folder, "source/to_target", "../target");
    };
    expect_prepared(add_links, "", {
        "std::filesystem::copy(in_folder(\"self\"), in_folder(\"c1\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"around\"), in_folder(\"c2\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"first\"), in_folder(\"c3\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::copy(in_folder(\"source\"), in_folder(\"target/c4\")).error_code == std::filesystem::errors::inside_itself",
        "std::filesystem::list(in_folder(\"self\"), true).is_ok()"
    }, [](const source_folder &folder) {
        EXPECT_FALSE(exists(folder, "c1/loop"));
        EXPECT_FALSE(exists(folder, "c2/in/loop"));
        EXPECT_FALSE(exists(folder, "c3/to_second/to_first"));
        EXPECT_FALSE(exists(folder, "target/c4/to_target"));
    });
}

TEST(standard_filesystem, error_codes) {
    const auto expect_code = [](const std::string &name, const uint32_t code) {
        expect_standard_run("import \"$lib/std/filesystem.shade\";\nexit i32(std::filesystem::errors::" + name + ");", "exit code " + std::to_string(code));
    };

    expect_code("other", errors::other);
    expect_code("not_found", errors::not_found);
    expect_code("access_denied", errors::access_denied);
    expect_code("already_exists", errors::already_exists);
    expect_code("not_a_folder", errors::not_a_folder);
    expect_code("is_a_folder", errors::is_a_folder);
    expect_code("folder_not_empty", errors::folder_not_empty);
    expect_code("different_device", errors::different_device);
    expect_code("no_space", errors::no_space);
    expect_code("too_many_open_files", errors::too_many_open_files);
    expect_code("in_use", errors::in_use);
    expect_code("invalid_path", errors::invalid_path);
    expect_code("inside_itself", errors::filesystem::inside_itself);
}

#ifdef PLATFORM_MACOS
TEST(standard_filesystem, times) {
    const auto set_times = [](const source_folder &folder) {
        const auto set = [&](const std::string_view name, const int64_t seconds) {
            folder.add(name, "");
            std::filesystem::last_write_time(folder.get(name), std::chrono::file_clock::from_sys(std::chrono::sys_seconds(std::chrono::seconds(seconds))));
        };
        set("now", 1798795800);
        set("before", -1);
    };
    expect_prepared(set_times, "", {
        "std::filesystem::get_info(in_folder(\"now\")).value.changed.nanoseconds == 1798795800000000000",
        "std::filesystem::get_info(in_folder(\"before\")).value.changed.nanoseconds == -1000000000"
    });
}

TEST(standard_filesystem, reasons_of_macos) {
    const auto add_special = [](const source_folder &folder) {
        ASSERT_EQ(mkfifo(folder.get("pipe").c_str(), 0600), 0);
        folder.add("closed/in/a.txt", "");
        std::filesystem::permissions(folder.get("closed/in"), std::filesystem::perms::none);
    };
    //otherwise, the folder cannot be removed after the test
    const auto open_again = [](const source_folder &folder) { std::filesystem::permissions(folder.get("closed/in"), std::filesystem::perms::owner_all); };
    expect_prepared(add_special, "", {
        "std::filesystem::get_info(in_folder(\"pipe\")).value.kind == std::filesystem::file_kind::other && std::filesystem::get_info(in_folder(\"pipe\")).value.size == 0",
        "std::filesystem::copy(in_folder(\"pipe\"), in_folder(\"b\")).error_code == std::filesystem::errors::other",
        "std::filesystem::list(in_folder(\"closed\")).is_ok()",
        "std::filesystem::list(in_folder(\"closed\"), true).error_code == std::filesystem::errors::access_denied",
        "std::filesystem::get_info(in_folder(\"closed/in/a.txt\")).error_code == std::filesystem::errors::access_denied",
        "!std::filesystem::exists(in_folder(\"closed/in/a.txt\"))",
        "std::filesystem::remove_all(in_folder(\"closed\")).error_code == std::filesystem::errors::access_denied",
        "std::filesystem::copy(in_folder(\"closed\"), in_folder(\"c\")).error_code == std::filesystem::errors::access_denied",
        "std::filesystem::create_folder(in_folder(\"a.txt/b\")).error_code == std::filesystem::errors::not_a_folder"
    }, open_again);
}
#endif
