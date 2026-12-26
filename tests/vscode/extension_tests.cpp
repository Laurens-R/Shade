//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <fstream>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <vendor/nlohmann/json.hpp>

#include <compiler/frontend/lang/symbol_utils.hpp>
#include <shared/toolset_version.hpp>

namespace {
    nlohmann::json read(const std::string_view name) {
        std::ifstream file(std::string(SHADE_TEST_EXTENSION_FOLDER) + "/" + std::string(name), std::ios::binary);

        return nlohmann::json::parse(file, nullptr, false);
    }

    /// The words of an expression such as `\b(if|else)\b`.
    std::vector<std::string> get_words(const std::string_view expression) {
        constexpr std::string_view start = "\\b(";
        constexpr std::string_view end = ")\\b";
        EXPECT_TRUE(expression.starts_with(start) && expression.ends_with(end)) << expression;

        return expression.substr(start.length(), expression.length() - start.length() - end.length())
            | std::views::split('|')
            | std::views::transform([](const auto &word) { return std::string(std::string_view(word)); })
            | std::ranges::to<std::vector>();
    }
}

//a new keyword must also get a colour
TEST(vscode_extension, colours_all_reserved_words) {
    const auto grammar = read("syntaxes/shade.tmLanguage.json");
    ASSERT_TRUE(grammar.is_object());
    std::vector<std::string> words;

    for (const auto &pattern : grammar.at("repository").at("reserved_words").at("patterns")) {
        words.append_range(get_words(pattern.at("match").get<std::string>()));
    }

    auto reserved_words = shade::symbol_utils::get_reserved_words() | std::ranges::to<std::vector<std::string>>();
    std::ranges::sort(words);
    std::ranges::sort(reserved_words);

    EXPECT_EQ(words, reserved_words);
}

TEST(vscode_extension, has_the_version_of_the_toolset) {
    const auto package = read("package.json");
    ASSERT_TRUE(package.is_object());

    EXPECT_EQ(package.at("version"), shade::current_toolset_version.get_text());
}
