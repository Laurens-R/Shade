//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/program_checker.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/file/byte_writer.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/bytecode/file/bytecode_fingerprint.hpp>
#include <shared/toolset_version.hpp>

#include "../../programs/compiled_source.hpp"
#include "file_bytes.hpp"

using shade::bytecode_file;
using shade::bytecode_file_error;
using shade::bytecode_file_error_kind;
using shade::bytecode_program;
using shade::bytecode_type;
using shade::c_type;
using shade::function_number;

namespace {
    constexpr auto largest_size = std::numeric_limits<size_t>::max();
    constexpr auto largest_number = std::numeric_limits<uint32_t>::max();

    /// A program in which every field of every struct has another value than the default one. It is not correct, because only the file matters here.
    bytecode_program create_complete_program() {
        bytecode_program program;
        program.functions = {
            {
                .name = "first",
                .signature = {.parameters = {bytecode_type::i8, bytecode_type::address}, .results = {bytecode_type::f64}, .has_object = true},
                .slots = {{.size = largest_size, .alignment = 8}, {.size = 3, .alignment = 2}},
                .blocks = {
                    {
                        .parameters = {shade::register_number{1}, shade::register_number{largest_number}},
                        .instructions = {
                            {.fixed_value = std::numeric_limits<uint64_t>::max(), .result = shade::register_number{0}, .first_operand = largest_number, .reference = largest_number, .position = shade::position_number{0}, .operand_count = std::numeric_limits<uint16_t>::max(), .operation = shade::opcode::exit, .type = bytecode_type::address, .result_count = std::numeric_limits<uint8_t>::max()},
                            {.fixed_value = 1, .result = shade::register_number{largest_number - 1}, .first_operand = 2, .reference = 3, .position = shade::position_number{largest_number - 1}, .operand_count = 4, .operation = shade::opcode::load, .type = bytecode_type::boolean, .result_count = 1},
                            {}
                        }
                    },
                    {}
                },
                .register_types = {bytecode_type::i16, bytecode_type::f32, bytecode_type::i8x16, bytecode_type::f64x4},
                .operands = {shade::register_number{7}, shade::register_number{largest_number}},
                .targets = {{.block = shade::block_number{1}, .first_argument = 2, .argument_count = 3}},
                .positions = {{.file = shade::file_number{1}, .line = largest_number}},
                .variable_argument_types = {c_type::f64, shade::c_struct{.size = 16, .alignment = 8, .floating_point_type = c_type::f32}},
                .reports_at_caller = true,
                .is_macro = true,
                .is_preserved = true
            },
            {.name = "second"}
        };
        program.start_function = function_number{0};
        program.end_function = function_number{1};
        program.module_variables = {{.path = "main::value", .size = 24, .alignment = 4}};
        program.constant_data = {"", "text", std::string("\0\xC3\xA9", 3)};
        program.external_functions = {
            {
                .kind = shade::external_function_kind::c_library,
                .declaration = {.path = "c::call", .parameter_types = {"i32", "ptr i8"}, .return_type = "bool"},
                .signature = {.parameters = {bytecode_type::i32}, .results = {bytecode_type::boolean, bytecode_type::i64}, .has_object = true},
                .c_signature = {.parameters = {c_type::u16, shade::c_struct{.size = 4, .alignment = 4}}, .result = c_type::boolean, .has_variable_arguments = true},
                .libraries = {{.only_for = shade::platform::windows, .library = "library", .name = "call"}, {.library = "other"}}
            }
        };
        program.callable_functions = {{.declaration = {.path = "main::run", .parameter_types = {"string"}, .return_type = "i64"}, .function = function_number{2}}};
        program.tests = {{.path = "main::check", .function = function_number{3}, .position = {.file = shade::file_number{1}, .line = 12}}};
        program.structs = {
            {
                .path = "main::point",
                .size = 32,
                .alignment = 8,
                .fields = {{.name = "x", .type = "i32", .offset = 0}, {.name = "y", .type = "const ref point", .offset = 16}},
                .step_function = function_number{3},
                .step_count = 4,
                .constructors = {{.parameter_types = {"i32", "string"}, .function = function_number{5}}, {.parameter_types = {"f64"}}},
                .has_zero_value = true,
                .zero_value_function = function_number{6},
                .is_preserved = true
            },
            //a release build has removed its functions
            {.path = "main::removed", .step_count = 2, .constructors = {{}}, .has_zero_value = true}
        };
        program.enums = {{.path = "main::color", .integer_type = "i64", .zero_value = std::numeric_limits<int64_t>::min()}};
        program.function_types = {{.name = "func(i32) -> i32", .function = function_number{7}}};
        program.release_object_function = function_number{8};
        program.release_value_function = function_number{9};
        program.release_function_value_function = function_number{10};
        program.release_host_value_function = function_number{11};
        program.share_text_function = function_number{12};
        program.release_text_function = function_number{largest_number};
        program.signatures = {{.parameters = {bytecode_type::f32}, .results = {bytecode_type::i16}, .has_object = true}};
        program.simd_rows = {{{}, {0, 127, 128, 255}}};
        program.files = {"main.shade", "other.shade"};
        program.is_debug_build = true;
        program.is_test_build = true;

        return program;
    }

    /// A small program that uses many parts of the bytecode, and that the verifier accepts.
    bytecode_program create_correct_program(const bool is_debug_build) {
        return compile_source(R"(
@external_c(library = "shade_test_library")
ref func add_integers(i32 count, ...) -> i64;
enum color { red = 2 }
struct part { string name; i32 id; constructor(i32 i) { id = i; } destructor() { id = 0; } }
@external_host
func call(ref func(i32) -> i32 f, color c, owned ref part p) -> i32;
string text = "some text";
func test(i32 a) -> i32 { if (a / 2 > 1) { return a; } return test(a + 1); }
part value = part(test(1));
if (add_integers(1, value.id) != 0) { exit call(test, color::red, new part(3)); }
)", is_debug_build);
    }

    std::vector<std::byte> write_correct_program() {
        return bytecode_file::write(create_correct_program(true));
    }

    /// The error of a file, or a kind that the reader never gives if there is none.
    bytecode_file_error read_error(const std::vector<std::byte> &bytes) {
        const auto program = bytecode_file::read(bytes);

        return program ? bytecode_file_error::create_unreadable() : program.error();
    }

    /// Whether the file gives an error, or a program that can be judged as `load` does it: with the verifier and the limits.
    void expect_judged(const std::vector<std::byte> &bytes) {
        if (const auto program = bytecode_file::read(bytes)) {
            (void) shade::program_checker::find_errors(*program);
        } else {
            EXPECT_EQ(program.error(), bytecode_file_error::create_damaged());
        }
    }

    /// The kind of error for a wrong byte in this place.
    bytecode_file_error_kind get_expected_kind(const size_t place) {
        if (place < version_place) {
            return bytecode_file_error_kind::no_bytecode;
        }

        if (place < fingerprint_place) {
            return bytecode_file_error_kind::other_version;
        }

        return place < size_place ? bytecode_file_error_kind::other_build : bytecode_file_error_kind::damaged;
    }

    void expect_same_program(const bytecode_program &program) {
        const auto bytes = bytecode_file::write(program);
        const auto result = bytecode_file::read(bytes);
        ASSERT_TRUE(result) << result.error().text;
        EXPECT_TRUE(*result == program);
        EXPECT_EQ(bytecode_file::write(*result), bytes);
    }
}

TEST(bytecode_file, header) {
    const auto bytes = bytecode_file::write({});
    shade::byte_writer expected;

    for (const char character : std::string_view("SHADESBC")) {
        expected.write_fixed(static_cast<uint8_t>(character));
    }

    expected.write_fixed(shade::current_toolset_version.first);
    expected.write_fixed(shade::current_toolset_version.second);
    expected.write_fixed(shade::current_toolset_version.third);
    expected.write_fixed(shade::bytecode_fingerprint::calculate());
    //every list, absent value and bool of an empty program takes one byte
    expected.write_fixed(uint64_t{22});
    ASSERT_EQ(bytes.size(), header_size + 22);
    EXPECT_TRUE(std::ranges::equal(expected.get_bytes(), std::span(bytes).first(32)));
    EXPECT_TRUE(std::ranges::all_of(std::span(bytes).subspan(header_size), [](const std::byte value) { return value == std::byte{0}; }));
}

TEST(bytecode_file, same_program_after_reading) {
    expect_same_program({});
    expect_same_program(create_complete_program());
    expect_same_program(create_correct_program(true));
    expect_same_program(create_correct_program(false));
}

TEST(bytecode_file, verifier_accepts_the_correct_program) {
    EXPECT_TRUE(shade::program_checker::find_errors(create_correct_program(true)).empty());
}

TEST(bytecode_file, texts_of_errors) {
    auto bytes = bytecode_file::write({});
    EXPECT_EQ(bytecode_file_error::create_unreadable().text, "The file cannot be read.");
    EXPECT_EQ(read_error({}).text, "The file does not contain Shade bytecode.");

    bytes.back() = std::byte{1};
    EXPECT_EQ(read_error(bytes).text, "The bytecode is damaged.");

    bytes[fingerprint_place] ^= std::byte{1};
    EXPECT_EQ(read_error(bytes).text, "The bytecode was made by another build of Shade.");

    //version 1.515.4 of the file, where the lowest byte of each number comes first
    std::ranges::copy(create_bytes({1, 0, 3, 2, 4, 0, 0, 0}), bytes.begin() + version_place);
    EXPECT_EQ(read_error(bytes).text, "The bytecode was made by version 1.515.4 of Shade, and this is version " + shade::current_toolset_version.get_text() + ".");
}

TEST(bytecode_file, file_that_ends_too_early) {
    for (const auto &file : {write_correct_program(), bytecode_file::write(create_complete_program())}) {
        for (size_t size = 0; size < file.size(); ++size) {
            SCOPED_TRACE(size);
            std::vector bytes(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size));
            EXPECT_EQ(read_error(bytes).kind, size < version_place ? bytecode_file_error_kind::no_bytecode : bytecode_file_error_kind::damaged);

            if (size >= header_size) {
                correct_header(bytes);
                EXPECT_EQ(read_error(bytes).kind, bytecode_file_error_kind::damaged);
            }
        }
    }
}

TEST(bytecode_file, bytes_after_the_last_field) {
    auto bytes = write_correct_program();
    bytes.push_back(std::byte{0});
    EXPECT_EQ(read_error(bytes), bytecode_file_error::create_damaged());

    correct_header(bytes);
    EXPECT_EQ(read_error(bytes), bytecode_file_error::create_damaged());
}

TEST(bytecode_file, every_changed_byte_is_noticed) {
    auto bytes = write_correct_program();

    for (size_t place = 0; place < bytes.size(); ++place) {
        SCOPED_TRACE(place);
        const auto correct_byte = bytes[place];

        for (const auto change : {std::byte{0x01}, std::byte{0x80}, std::byte{0xFF}}) {
            bytes[place] = correct_byte ^ change;
            EXPECT_EQ(read_error(bytes).kind, get_expected_kind(place));
        }

        bytes[place] = correct_byte;
    }
}

TEST(bytecode_file, every_changed_byte_with_a_correct_checksum_can_be_judged) {
    for (const auto &file : {write_correct_program(), bytecode_file::write(create_complete_program())}) {
        auto bytes = file;

        for (size_t place = header_size; place < bytes.size(); ++place) {
            SCOPED_TRACE(place);
            const auto correct_byte = bytes[place];

            //another small number, a number that continues in the next byte, no number, and one that is too large for an enum
            for (const auto value : {correct_byte ^ std::byte{0x01}, correct_byte ^ std::byte{0x80}, std::byte{0x00}, std::byte{0x7F}}) {
                bytes[place] = value;
                correct_header(bytes);
                expect_judged(bytes);
            }

            bytes[place] = correct_byte;
        }
    }
}
