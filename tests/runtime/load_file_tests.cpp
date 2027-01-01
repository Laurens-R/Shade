//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/load_error.hpp>
#include <runtime/runtime.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/toolset_version.hpp>

#include "../bytecode/file/file_bytes.hpp"
#include "../programs/compiled_source.hpp"
#include "../source/source_folder.hpp"

using shade::load_error;
using shade::load_error_kind;
using shade::runtime;

namespace {
    using load_result = std::expected<void, std::vector<load_error>>;

    /// One of the three ways to load.
    using load_function = std::function<load_result(runtime &)>;

    std::vector<std::byte> create_file(const std::string_view source, const bool is_debug_build = false) {
        return shade::bytecode_file::write(compile_source(source, is_debug_build));
    }

    std::string_view get_text(const std::span<const std::byte> bytes) {
        return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
    }

    /// Loads the bytes in both ways. Each time, `use` gets the runtime and the result.
    void load_both(const std::span<const std::byte> bytes, const std::function<void(runtime &)> &add, const std::function<void(runtime &, const load_result &)> &use) {
        const source_folder folder;
        folder.add("game.sbc", get_text(bytes));

        {
            SCOPED_TRACE("load_file");
            runtime runtime;
            add(runtime);
            const auto loaded = runtime.load_file(folder.get("game.sbc"));
            use(runtime, loaded);
        }

        {
            SCOPED_TRACE("load_bytes");
            runtime runtime;
            add(runtime);
            const auto loaded = runtime.load_bytes(bytes);
            use(runtime, loaded);
        }
    }

    void expect_cannot_run(runtime &runtime) {
        EXPECT_THROW((void) runtime.run(), std::logic_error);
        EXPECT_THROW((void) runtime.load({}), std::logic_error);
        EXPECT_THROW((void) runtime.load_file("game.sbc"), std::logic_error);
        EXPECT_THROW((void) runtime.load_bytes({}), std::logic_error);
    }

    void expect_error(const std::span<const std::byte> bytes, const std::string_view text) {
        load_both(bytes, [](runtime &) { }, [&](runtime &runtime, const load_result &loaded) {
            ASSERT_FALSE(loaded.has_value()) << text;
            EXPECT_EQ(loaded.error(), (std::vector<load_error>{{.kind = load_error_kind::invalid_bytecode, .text = std::string(text), .path = ""}}));
            expect_cannot_run(runtime);
        });
    }

    int32_t multiply(const int32_t first, const int32_t second) {
        return first * second;
    }
}

TEST(load_file, program_that_calls_the_host) {
    constexpr std::string_view source = "@external_host\nfunc multiply(i32 a, i32 b) -> i32;\nfunc add(i32 a, i32 b) -> i32 { return a + b; }\nexit multiply(6, 7);";

    for (const bool is_debug_build : {true, false}) {
        load_both(create_file(source, is_debug_build), [](runtime &runtime) { runtime.add_function<&multiply>("multiply"); }, [](runtime &runtime, const load_result &loaded) {
            ASSERT_TRUE(loaded.has_value()) << loaded.error().front().text;
            EXPECT_EQ(runtime.run(), 42);
        });
    }
}

TEST(load_file, host_calls_the_program) {
    load_both(create_file("@preserve func add(i32 a, i32 b) -> i32 { return a + b; }"), [](runtime &) { }, [](runtime &runtime, const load_result &loaded) {
        ASSERT_TRUE(loaded.has_value()) << loaded.error().front().text;
        ASSERT_EQ(runtime.run(), 0);
        const auto add = runtime.find_function<int32_t(int32_t, int32_t)>("add");
        ASSERT_TRUE(add);
        EXPECT_EQ((*add)(2, 3), 5);
    });
}

TEST(load_file, bytes_are_not_needed_after_loading) {
    runtime runtime;
    ASSERT_TRUE(runtime.load_bytes(create_file("i32 zero = 0;\nexit 1 / zero;")).has_value());

    const auto result = runtime.run();
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(std::string_view(result.error().what()), "main.shade:2: An integer is divided by zero.");
}

TEST(load_file, difference_with_the_host) {
    //the same error as that of `load`
    load_both(create_file("@external_host\nfunc multiply(i32 a, i32 b) -> i32;\nexit multiply(6, 7);"), [](runtime &) { }, [](runtime &runtime, const load_result &loaded) {
        ASSERT_FALSE(loaded.has_value());
        ASSERT_EQ(loaded.error().size(), 1);
        EXPECT_EQ(loaded.error().front().kind, load_error_kind::function_is_missing);
        EXPECT_EQ(loaded.error().front().path, "multiply");
        expect_cannot_run(runtime);
    });
}

TEST(load_file, errors_of_the_contents) {
    const auto file = create_file("exit 42;");
    expect_error({}, "The file does not contain Shade bytecode.");
    expect_error(create_bytes({1, 2, 3}), "The file does not contain Shade bytecode.");

    auto other_version = file;
    other_version[version_place] = std::byte{9};
    other_version[version_place + 2] = std::byte{8};
    other_version[version_place + 4] = std::byte{7};
    const auto version = shade::current_toolset_version.get_text();
    expect_error(other_version, "The bytecode was made by version 9.8.7 of Shade, and this is version " + version + ".");

    auto other_build = file;
    other_build[fingerprint_place] ^= std::byte{1};
    expect_error(other_build, "The bytecode was made by another build of Shade.");

    auto damaged = file;
    damaged.back() ^= std::byte{1};
    expect_error(damaged, "The bytecode is damaged.");
    expect_error(std::span(file).first(file.size() - 1), "The bytecode is damaged.");
}

TEST(load_file, file_that_cannot_be_read) {
    const source_folder folder;

    //a folder can be opened on macOS, but not read
    for (const std::string_view name : {"missing.sbc", ""}) {
        runtime runtime;
        const auto loaded = runtime.load_file(folder.get(name));
        ASSERT_FALSE(loaded.has_value()) << name;
        EXPECT_EQ(loaded.error(), (std::vector<load_error>{{.kind = load_error_kind::file_cannot_be_read, .text = "The file cannot be read.", .path = ""}}));
        expect_cannot_run(runtime);
    }
}

TEST(load_file, file_that_does_not_fit_in_memory) {
    //this uses no room on the disk, but not every disk can have such a file
    constexpr uintmax_t size = uintmax_t{1} << 50;
    const source_folder folder;
    folder.add("game.sbc", "");
    std::error_code error;
    std::filesystem::resize_file(folder.get("game.sbc"), size, error);

    if (error) {
        GTEST_SKIP() << "This disk cannot have a file that is large enough.";
    }

    runtime runtime;
    const auto loaded = runtime.load_file(folder.get("game.sbc"));
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error(), (std::vector<load_error>{{.kind = load_error_kind::no_memory_left, .text = "There is not enough memory for the program.", .path = ""}}));
    expect_cannot_run(runtime);
}

TEST(load_file, only_one_way_to_load_once) {
    const auto file = create_file("exit 42;");
    const source_folder folder;
    folder.add("game.sbc", get_text(file));
    const std::vector<load_function> ways = {
        [](runtime &runtime) { return runtime.load({}); },
        [&](runtime &runtime) { return runtime.load_file(folder.get("game.sbc")); },
        [&](runtime &runtime) { return runtime.load_bytes(file); }
    };

    for (const auto &first : ways) {
        for (const auto &second : ways) {
            runtime runtime;
            ASSERT_TRUE(first(runtime).has_value());
            EXPECT_THROW((void) second(runtime), std::logic_error);
            //the first program is still there
            EXPECT_TRUE(runtime.run().has_value());
            EXPECT_THROW((void) second(runtime), std::logic_error);
        }
    }
}
