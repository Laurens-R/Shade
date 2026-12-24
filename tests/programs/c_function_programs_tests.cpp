//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/platform.hpp>

#include "compiled_source.hpp"

namespace {
    /// Runs a program that can use the C library of the tests, and describes how it ended.
    std::string describe_run(const std::string_view source) {
        shade::runtime runtime;
        runtime.add_library_folder(SHADE_TEST_LIBRARY_FOLDER);

        if (const auto loaded = runtime.load(compile_source(source)); !loaded) {
            return "load error: " + loaded.error().front().text;
        }

        const auto result = runtime.run();

        return result ? "exit code " + std::to_string(*result) : result.error().what();
    }
}

TEST(c_function_programs, every_type) {
    EXPECT_EQ(describe_run(R"(
@external_c(library = "shade_test_library", name = "return_i8")
ref func get_i8(i8 value) -> i8;
@external_c(library = "shade_test_library", name = "return_u16")
ref func get_u16(u16 value) -> u16;
@external_c(library = "shade_test_library")
ref func return_i64(i64 value) -> i64;
@external_c(library = "shade_test_library")
ref func return_f32(f32 value) -> f32;
@external_c(library = "shade_test_library")
ref func return_f64(f64 value) -> f64;
@external_c(library = "shade_test_library")
ref func return_bool(bool value) -> bool;
i8 a = -5;
u16 b = 65000;
f32 c = 1.5;
if (i32(get_i8(a)) != -5) { exit 1; }
if (i32(get_u16(b)) != 65000) { exit 2; }
if (return_i64(-5000000000) != -5000000000) { exit 3; }
if (return_f32(c) != c) { exit 4; }
if (return_f64(-2.25) != -2.25) { exit 5; }
if (return_bool(false) || !return_bool(true)) { exit 6; }
)"), "exit code 0");
}

TEST(c_function_programs, variable_arguments) {
    EXPECT_EQ(describe_run(R"(
@external_c(library = "shade_test_library")
ref func add_integers(i32 count, ...) -> i64;
@external_c(library = "shade_test_library")
ref func add_numbers(i32 count, ...) -> f64;
f32 half = 0.5;
if (add_numbers(3, 1.5, half, 2.0) != 4.0) { exit 1; }
if (add_integers(0) != 0) { exit 2; }
exit i32(add_integers(4, 10, 20, 5, 7));
)"), "exit code 42");
}

TEST(c_function_programs, library_for_each_platform) {
    const auto other = shade::current_platform == shade::platform::macos ? "windows" : "macos";
    const auto current = shade::get_properties(shade::current_platform).name;

    EXPECT_EQ(describe_run("@external_c(library = \"other\", platform = \"" + std::string(other) + "\")\n@external_c(library = \"shade_test_library\", platform = \"" + std::string(current) + "\", name = \"return_i64\")\nref func get(i64 value) -> i64;\nexit i32(get(12));"), "exit code 12");
    EXPECT_EQ(describe_run("@external_c(library = \"other\", platform = \"" + std::string(other) + "\")\nref func get(i64 value) -> i64;\n\nexit i32(get(12));"), "main.shade:4: The C function `get` has no library for this platform.");
}

TEST(c_function_programs, function_that_does_not_exist) {
    constexpr std::string_view declaration = "@external_c(library = \"shade_test_library\")\nref func missing();\n";
    //only a call is an error
    EXPECT_EQ(describe_run(std::string(declaration) + "exit 5;"), "exit code 5");
    EXPECT_EQ(describe_run(std::string(declaration) + "missing();"), "main.shade:3: The library `shade_test_library` has no function `missing`.");
}

TEST(c_function_programs, library_that_does_not_exist) {
    const auto text = describe_run("@external_c(library = \"library_that_does_not_exist\")\nref func missing();\nmissing();");
    EXPECT_TRUE(text.starts_with("main.shade:3: The library `library_that_does_not_exist` cannot be loaded: ")) << text;
}

TEST(c_function_programs, structs) {
    EXPECT_EQ(describe_run(R"(
struct bytes_3 { u8[3] v; }
struct f32_3 { f32[3] v; }
struct bytes_24 { i64[3] v; }
struct mixed_16 { f64 a; i64 b; }
@external_c(library = "shade_test_library")
ref func return_bytes_3(bytes_3 value, i32 number) -> bytes_3;
@external_c(library = "shade_test_library")
ref func return_f32_3(f32_3 value, i32 number) -> f32_3;
@external_c(library = "shade_test_library")
ref func return_bytes_24(bytes_24 value, i32 number) -> bytes_24;
@external_c(library = "shade_test_library")
ref func return_mixed_16(mixed_16 value, i32 number) -> mixed_16;
@external_c(library = "shade_test_library")
ref func store_bytes_24(ptr bytes_24 structs, ptr f64 numbers, bytes_24 value, i8 number);
func main() {
    bytes_3 a = return_bytes_3({ v = { 1, 2, 3 } }, 5);
    if (a.v[0] != 1 || a.v[1] != 2 || a.v[2] != 3) { exit 1; }
    f32_3 b = { v = { 1.5, 2.5, 3.5 } };
    b = return_f32_3(b, 5);
    if (b.v[0] != 1.5 || b.v[1] != 2.5 || b.v[2] != 3.5) { exit 2; }
    bytes_24 c = { v = { 4, 5, 6 } };
    if (return_bytes_24(c, 5).v[2] != 6 || return_bytes_24(c, 4).v[2] != 0) { exit 3; }
    if (return_mixed_16({ a = 1.5, b = -7 }, 5).b != -7) { exit 4; }
    bytes_24 stored;
    f64 number = 0.0;
    store_bytes_24(stored, number, c, -9);
    if (stored.v[0] != 4 || stored.v[1] != 5 || stored.v[2] != 6 || number != -9.0) { exit 5; }
}
)"), "exit code 0");
}

TEST(c_function_programs, structs_as_variable_arguments) {
    EXPECT_EQ(describe_run(R"(
struct f64_3 { f64[3] v; }
@external_c(library = "shade_test_library")
ref func store_variable_f64_3(f64_3[2] structs, f64[2] numbers, i32 count, ...);
func main() {
    f64_3[2] structs;
    f64[2] numbers;
    f64_3 a = { v = { 1.0, 2.0, 3.0 } };
    i8 small = 7;
    store_variable_f64_3(structs, numbers, 2, a, small, f64_3 { v = { 4.0, 5.0, 6.0 } }, i32(8));
    exit i32(structs[0].v[0] * 1000.0 + structs[1].v[2] * 100.0 + numbers[0] * 10.0 + numbers[1]);
}
)"), "exit code 1678");
}

TEST(c_function_programs, addresses) {
    EXPECT_EQ(describe_run(R"(
@external_c(library = "shade_test_library")
ref func change_address(ptr ptr i32 address, ptr i32 second);
@external_c(library = "shade_test_library")
ref func return_address(ref i32 address) -> ref i32;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_first(i32[3] values) -> ptr i32;
i32 a = 1;
i32 b = 2;
ptr i32 p := a;
change_address(p, b);
p = 5;
return_address(a) = 7;
if (return_address(null) !== null) { exit 1; }
i32[3] values = { 1, 2, 3 };
get_first(values)[2] = 9;
exit a * 100 + b * 10 + values[2];
)"), "exit code 759");
    EXPECT_EQ(describe_run("@external_c(library = \"shade_test_library\")\nref func return_address(ref i32 address) -> ref i32;\ni32 a = return_address(null);"), "main.shade:3: A value that is null is used.");
}

TEST(c_function_programs, returned_enum_is_checked) {
    constexpr std::string_view source = R"(
enum i64 color { red = 1, green = 5 }
@external_c(library = "shade_test_library", name = "return_i64")
ref func get_color(i64 value) -> color;
)";

    EXPECT_EQ(describe_run(std::string(source) + "exit i32(get_color(5));"), "exit code 5");
    EXPECT_EQ(describe_run(std::string(source) + "get_color(2);"), "main.shade:5: No name of the enum has this value.");
}

TEST(c_function_programs, variable_arguments_between_values_that_are_still_needed) {
    EXPECT_EQ(describe_run(R"(
@external_c(library = "shade_test_library")
ref func add_numbers(i32 count, ...) -> f64;
func test(i32 a, i32 b, i32 c, i32 d) -> i32 {
    return a + b * (c + i32(add_numbers(3, 1.5, 2.5, 3.0)) * d) + a * b * c * d;
}
exit test(1, 2, 3, 4);)"), "exit code 87");
}

TEST(c_function_programs, variable_with_an_owner_stays_the_owner) {
    EXPECT_EQ(describe_run(R"(
struct number { i32 value; }
@external_c(library = "shade_test_library", name = "return_address")
ref func get_number(ref number address) -> ref number;
func test() -> i32 {
    owned ref number a := new { value = 5 };
    get_number(a).value += 2;
    return a.value;
}
exit test();
)"), "exit code 7");
}

TEST(c_function_programs, arrays_for_the_library_of_the_system) {
    const std::string source = R"(
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func memcmp(const i32[] first, const i32[] second, u64 size) -> i32;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func memset(i32[] target, i32 value, u64 size) -> ptr i32;

func test() -> i32 {
    i32[3] fixed = { 1, 2, 3 };
    owned i32[] own := { 1, 2, 3 };
    i32[] borrowed := own;
    if (memcmp(fixed, borrowed, 12) != 0 || memcmp(own, { 1, 2, 3 }, 12) != 0) { return 1; }
    if (memset(own, 0, 8) :== null || own[0] != 0 || own[1] != 0 || own[2] != 3) { return 2; }
    if (memcmp(fixed, own, 12) == 0) { return 3; }
    //C gets a null address
    if (memset(null, 0, 0) !== null) { return 4; }
    borrowed := null;
    return memset(borrowed, 0, 0) :== null ? 0 : 5;
}
exit test();
)";
    EXPECT_EQ(describe_run(source), "exit code 0");
}
