//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "standard_program.hpp"

namespace {
    constexpr std::string_view import = "import \"$lib/std/result.shade\";\n";

    void expect_result_run(const std::string_view statements, const std::string_view description) {
        expect_standard_run(std::string(import) + std::string(statements), description);
    }
}

TEST(standard_result, without_a_value) {
    expect_result_run(R"(
std::result a;
if (!a.is_ok() || a.error_code != 0 || a.error_text != null) { exit 1; }
a.error_code = 5;
a.error_text = "five";
if (a.is_ok()) { exit 2; }
exit i32(a.error_code) + i32(lengthof(a.error_text));
)", "exit code 9");
}

TEST(standard_result, with_a_value) {
    expect_result_run(R"(
func divide(i32 a, i32 b) -> std::result<i32> {
    std::result<i32> quotient;

    if (b == 0) {
        quotient.error_code = 100000;
        quotient.error_text = "The divisor is 0.";
    } else {
        quotient.value = a / b;
    }

    return quotient;
}

std::result<i32> a = divide(42, 2);
std::result<i32> b = divide(42, 0);
if (!a.is_ok() || a.error_text != null) { exit 1; }
if (b.is_ok() || b.value != 0 || b.error_text != "The divisor is 0.") { exit 2; }
exit a.value;
)", "exit code 21");
}

TEST(standard_result, constructors) {
    expect_result_run(add_conditions(R"(
std::result only_code = std::result(7);
std::result with_text = std::result(8, "eight");
std::result<string> value_only_code = std::result<string>(7);
std::result<string> value_with_text = std::result<string>(8, "eight");
string text = "abc";
std::result<string> value = std::result<string>(text);
)", {
        "only_code.error_code == 7 && only_code.error_text == null",
        "with_text.error_code == 8 && with_text.error_text == \"eight\"",
        "value_only_code.error_code == 7 && value_only_code.error_text == null && value_only_code.value == null",
        "value_with_text.error_code == 8 && value_with_text.error_text == \"eight\" && value_with_text.value == null",
        "value.is_ok() && value.error_text == null && value.value == \"abc\"",
        "std::result_ok.is_ok() && std::result_ok.error_text == null"
    }), all_conditions_hold);
}

TEST(standard_result, value_with_an_owner) {
    //each object is released once, whether it is moved out of the result or not
    expect_result_run(R"(
i32 released = 0;
struct file { i32 id; destructor() { if (id > 0) { released += id; } } }

func open(i32 id) -> std::result<file> {
    std::result<file> opened;
    opened.value.id = id;

    return opened;
}

func use() {
    std::result<file> a = open(1);
    file moved <- a.value;
    std::result<file> b = open(10);
    std::result<owned i32[]> numbers;
    numbers.value := { 1, 2, 3 };
    owned i32[] taken <- numbers.value;
    released += i32(lengthof(taken)) * 100;
}

use();
exit released;
)", "exit code 311");
}

TEST(standard_result, both_structs_in_another_module) {
    expect_result_run(R"(
module std {
    module mine {
        func check() -> result { return result(7, "seven"); }
        func get() -> result<u8> { u8 eight = 8; return result<u8>(eight); }
    }
}
exit i32(std::mine::check().error_code) * 10 + i32(std::mine::get().value);
)", "exit code 78");
}

TEST(standard_result, codes_have_one_meaning) {
    constexpr uint32_t last_shared_code = 999;
    constexpr uint32_t codes_per_module = 1000;
    const std::map<std::string, uint32_t> first_codes = {{"console", 1000}, {"file", 2000}, {"filesystem", 3000}, {"time", 4000}};
    const std::regex constant("const u32 (\\w+) = (\\d+);");
    std::map<uint32_t, std::string> names;

    for (const auto &[module, first_code] : first_codes) {
        SCOPED_TRACE(module);
        std::ifstream file(std::filesystem::path(SHADE_TEST_COMMAND_FOLDER) / "lib/std" / (module + ".shade"));
        const std::string source{std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
        size_t count = 0;

        for (std::sregex_iterator match(source.begin(), source.end(), constant); match != std::sregex_iterator(); ++match) {
            const auto name = (*match)[1].str();
            const auto code = static_cast<uint32_t>(std::stoul((*match)[2].str()));
            EXPECT_EQ(names.try_emplace(code, name).first->second, name) << code;
            EXPECT_TRUE((code > 0 && code <= last_shared_code) || (code >= first_code && code < first_code + codes_per_module)) << name;
            count++;
        }

        EXPECT_GT(count, 0);
    }
}
