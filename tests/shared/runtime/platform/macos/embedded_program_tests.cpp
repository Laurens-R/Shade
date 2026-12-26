//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <sys/wait.h>

#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/runtime/embedded_program.hpp>

#include "../../../../programs/compiled_source.hpp"
#include "../../executable_copy.hpp"
#include "universal_file.hpp"

using shade::embedded_program;
using shade::embedded_program_find_error;

namespace {
    /// Returns the exit code, or nothing if the program was ended by a signal, such as for a wrong signature.
    std::optional<int> run(const std::string &command, const std::filesystem::path &path) {
        const int status = std::system((command + " '" + path.string() + "' > /dev/null 2>&1").c_str());

        return WIFEXITED(status) ? std::optional(WEXITSTATUS(status)) : std::nullopt;
    }

    void expect_damaged(const std::filesystem::path &path) {
        const auto found = embedded_program::find(path);
        ASSERT_FALSE(found.has_value());
        EXPECT_EQ(found.error(), embedded_program_find_error::bytecode_is_damaged);
    }

    void remove_signature(const executable_copy &executable) {
        ASSERT_EQ(run("/usr/bin/codesign --remove-signature", executable.path), 0);
    }

    void expect_valid_signature(const executable_copy &executable) {
        EXPECT_EQ(run("/usr/bin/codesign --verify --strict", executable.path), 0);
    }

    template<typename stored>
    stored read(const executable_copy &executable, const uint64_t offset) {
        stored value{};
        std::ifstream file(executable.path, std::ios::binary);
        file.seekg(static_cast<std::streamoff>(offset));
        file.read(reinterpret_cast<char *>(&value), sizeof(stored));
        EXPECT_FALSE(file.fail());

        return value;
    }

    /// Where the size of the bytecode is, in a file without a signature.
    uint64_t get_size_offset(const executable_copy &executable) {
        return std::filesystem::file_size(executable.path) - 16;
    }

    uint64_t get_last_segment_start(const executable_copy &executable) {
        const auto header = read<mach_header_64>(executable, 0);
        uint64_t offset = sizeof(mach_header_64);
        uint64_t start = 0;

        for (uint32_t index = 0; index < header.ncmds; index++) {
            const auto command = read<load_command>(executable, offset);

            if (command.cmd == LC_SEGMENT_64) {
                start = read<segment_command_64>(executable, offset).fileoff;
            }

            offset += command.cmdsize;
        }

        return start;
    }
}

TEST(embedded_program_macos, empty_bytecode) {
    const executable_copy executable;
    executable.add({});
    executable.expect_bytecode({});
    expect_valid_signature(executable);
}

TEST(embedded_program_macos, signature_is_valid) {
    for (const size_t size : {1, 15, 16, 17, 100'000}) {
        const executable_copy executable;
        executable.add(executable_copy::create_bytes(size));
        expect_valid_signature(executable);
    }
}

TEST(embedded_program_macos, copy_starts) {
    const executable_copy executable;
    //wrong use, because there is no file
    EXPECT_EQ(run("", executable.path), 2);
}

TEST(embedded_program_macos, executable_with_bytecode_starts) {
    const executable_copy executable;
    //these bytes are not a bytecode file, which is an error of the program itself
    executable.add(executable_copy::create_bytes(1000));
    EXPECT_EQ(run("", executable.path), 1);
}

TEST(embedded_program_macos, signed_again) {
    const executable_copy executable;
    const auto bytecode = shade::bytecode_file::write(compile_source("exit 42;"));
    executable.add(bytecode);

    //what a program needs for the notarization of Apple. The entitlement allows it to make machine code in memory.
    const auto entitlements = executable.get("entitlements.plist");
    std::ofstream(entitlements) << R"(<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>com.apple.security.cs.allow-jit</key><true/></dict></plist>)";
    ASSERT_EQ(run("/usr/bin/codesign --force --sign - --options runtime --identifier shade.test.with.a.longer.name --entitlements '" + entitlements.string() + "'", executable.path), 0);

    expect_valid_signature(executable);
    executable.expect_bytecode(bytecode);
    EXPECT_EQ(run("", executable.path), 42);
}

TEST(embedded_program_macos, executable_without_signature) {
    const executable_copy executable;
    remove_signature(executable);
    executable.expect_no_bytecode();

    const auto bytecode = executable_copy::create_bytes(1001);
    executable.add(bytecode);
    expect_valid_signature(executable);
    executable.expect_bytecode(bytecode);

    remove_signature(executable);
    executable.expect_bytecode(bytecode);
}

TEST(embedded_program_macos, end_is_at_a_multiple_of_16_bytes) {
    for (const size_t size : {1, 15, 16, 17}) {
        const executable_copy executable;
        executable.add(executable_copy::create_bytes(size));
        remove_signature(executable);

        const auto size_offset = get_size_offset(executable);
        EXPECT_EQ(size_offset % 16, 0) << "size " << size;
        EXPECT_EQ(read<uint64_t>(executable, size_offset), size);
    }
}

TEST(embedded_program_macos, damaged_size) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));
    remove_signature(executable);
    const auto size_offset = get_size_offset(executable);
    const uint64_t largest_size = size_offset - get_last_segment_start(executable);

    for (const uint64_t size : {largest_size + 1, size_offset, size_offset + 1, std::numeric_limits<uint64_t>::max()}) {
        executable.overwrite(size_offset, size);
        const auto found = embedded_program::find(executable.path);
        ASSERT_FALSE(found.has_value()) << "size " << size;
        EXPECT_EQ(found.error(), embedded_program_find_error::bytecode_is_damaged);
    }
}

TEST(embedded_program_macos, end_without_its_text) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));
    remove_signature(executable);
    executable.overwrite(get_size_offset(executable) + 8, 'X');
    executable.expect_no_bytecode();
}

TEST(embedded_program_macos, other_kinds_of_executables) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));

    for (const uint32_t magic : {MH_MAGIC, MH_CIGAM_64, FAT_MAGIC, FAT_CIGAM, FAT_CIGAM_64}) {
        executable.overwrite(0, magic);
        expect_damaged(executable.path);
    }
}

TEST(embedded_program_macos, damaged_headers) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));
    const auto header = read<mach_header_64>(executable, 0);
    const auto command = read<load_command>(executable, sizeof(mach_header_64));

    for (const uint32_t size : {0U, 7U, 8U, header.sizeofcmds + 1, std::numeric_limits<uint32_t>::max()}) {
        executable.overwrite(sizeof(mach_header_64), load_command{.cmd = LC_SEGMENT_64, .cmdsize = size});
        expect_damaged(executable.path);
    }

    executable.overwrite(sizeof(mach_header_64), command);

    for (const uint32_t count : {0U, 1U, header.ncmds + 1, std::numeric_limits<uint32_t>::max()}) {
        auto changed_header = header;
        changed_header.ncmds = count;
        executable.overwrite(0, changed_header);
        expect_damaged(executable.path);
    }

    for (const uint32_t size : {0U, 8U, header.sizeofcmds - 1}) {
        auto changed_header = header;
        changed_header.sizeofcmds = size;
        executable.overwrite(0, changed_header);
        expect_damaged(executable.path);
    }

    //the headers are correct again
    executable.overwrite(0, header);
    executable.expect_bytecode(executable_copy::create_bytes(100));
}

TEST(embedded_program_macos, universal_file) {
    const auto bytecode = executable_copy::create_bytes(1001);

    for (const bool is_signed : {true, false}) {
        const executable_copy executable;
        const auto path = executable.get("universal");
        universal_file<fat_arch>::write(executable.path, path);
        const auto nothing = embedded_program::find(path);
        ASSERT_TRUE(nothing.has_value());
        EXPECT_FALSE(nothing->has_value());
        //bytecode can only be added to an executable for one processor
        EXPECT_FALSE(embedded_program::add(path, bytecode).has_value());

        executable.add(bytecode);

        if (!is_signed) {
            remove_signature(executable);
        }

        for (const auto &write : {universal_file<fat_arch>::write, universal_file<fat_arch_64>::write}) {
            write(executable.path, path, true);
            const auto found = embedded_program::find(path);
            ASSERT_TRUE(found.has_value() && found->has_value());
            EXPECT_TRUE(**found == bytecode);

            write(executable.path, path, false);
            expect_damaged(path);
        }
    }
}

TEST(embedded_program_macos, damaged_universal_file) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));
    const auto path = executable.get("universal");

    for (const auto &write : {universal_file<fat_arch>::write, universal_file<fat_arch_64>::write}) {
        write(executable.path, path, true);
        const auto size = std::filesystem::file_size(path);

        //the part is not complete, or not even its description
        for (const uintmax_t part_size : {size / 2, uintmax_t{16'384}, uintmax_t{40}, uintmax_t{30}, uintmax_t{8}, uintmax_t{4}}) {
            std::filesystem::resize_file(path, part_size);
            expect_damaged(path);
        }
    }
}
