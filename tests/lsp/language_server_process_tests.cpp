//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "../shared/runtime/run_process.hpp"
#include "../source/source_folder.hpp"

namespace {
    std::string make_message(const std::string_view text) {
        return std::format("Content-Length: {}\r\n\r\n{}", text.length(), text);
    }
}

//all other tests use the class, so this one only shows that the program is connected to its streams
TEST(language_server_process, answers_on_the_standard_output) {
    const source_folder folder;
    folder.add("input.txt", make_message(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})")
        + make_message(R"({"jsonrpc":"2.0","id":2,"method":"shutdown"})")
        + make_message(R"({"jsonrpc":"2.0","method":"exit"})"));

    const auto result = run_process(folder, SHADE_TEST_LANGUAGE_SERVER, {}, std::filesystem::current_path(), folder.get("input.txt"));

    EXPECT_EQ(result.exit_code, 0);
    EXPECT_EQ(result.errors, "");
    EXPECT_TRUE(result.output.starts_with("Content-Length: ")) << result.output;
    EXPECT_NE(result.output.find("\r\n\r\n{"), std::string::npos) << result.output;
    EXPECT_TRUE(result.output.ends_with(make_message(R"({"id":2,"jsonrpc":"2.0","result":null})"))) << result.output;
}
