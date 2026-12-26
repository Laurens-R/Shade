//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/source/source_finder.hpp>
#include <integrations/lsp/document_uri.hpp>

namespace {
    /// The path as UTF-8 with `/`, or `none`.
    std::string get_path(const std::string_view uri) {
        const auto path = shade::document_uri::get_path(uri);

        return path ? shade::source_finder::get_text(path->generic_u8string()).to_std_string() : "none";
    }

    std::string get_uri(const std::string_view path) {
        return shade::document_uri::get_uri(shade::source_finder::get_path(path));
    }
}

TEST(document_uri, path_of_a_file) {
    EXPECT_EQ(get_path("file:///Users/me/main.shade"), "/Users/me/main.shade");
    EXPECT_EQ(get_path("file:///"), "/");
}

TEST(document_uri, encoded_characters) {
    EXPECT_EQ(get_path("file:///a%20b/%C3%A9%e2%82%ac.shade"), "/a b/é€.shade");
    EXPECT_EQ(get_path("file:///é€ .shade"), "/é€ .shade");
    EXPECT_EQ(get_path("file:///a+b"), "/a+b");
    EXPECT_EQ(get_path("file:///100%25%20a%23b%3Fc"), "/100% a#b?c");
    EXPECT_EQ(get_path("file:///%2541"), "/%41");
}

TEST(document_uri, percent_sign_that_encodes_nothing_stays) {
    EXPECT_EQ(get_path("file:///a%"), "/a%");
    EXPECT_EQ(get_path("file:///a%4"), "/a%4");
    EXPECT_EQ(get_path("file:///a%4g"), "/a%4g");
    EXPECT_EQ(get_path("file:///a%g4"), "/a%g4");
    EXPECT_EQ(get_path("file:///a%-1"), "/a%-1");
    EXPECT_EQ(get_path("file:///a%%41"), "/a%A");
}

TEST(document_uri, scheme_and_authority) {
    EXPECT_EQ(get_path("FILE:///a"), "/a");
    EXPECT_EQ(get_path("file://localhost/a"), "/a");
    EXPECT_EQ(get_path("file://LocalHost/a"), "/a");
    EXPECT_EQ(get_path("file:/a"), "/a");
    EXPECT_EQ(get_path("file://server/share/a%20b"), "//server/share/a b");
}

TEST(document_uri, query_and_fragment_are_not_a_part_of_the_path) {
    EXPECT_EQ(get_path("file:///a?b=/c"), "/a");
    EXPECT_EQ(get_path("file:///a#L10"), "/a");
}

TEST(document_uri, no_path_for_another_text) {
    const std::string_view texts[] = {
        "",
        "file",
        "file:",
        "file://",
        "file://server",
        "file:a.shade",
        "files:///a",
        "untitled:Untitled-1",
        "https://localhost/a",
        "git:/a.shade?ref",
        "/Users/me/main.shade",
        "file:///%FF"
    };

    for (const auto text : texts) {
        EXPECT_EQ(get_path(text), "none") << text;
    }
}

TEST(document_uri, uri_of_a_path) {
    EXPECT_EQ(get_uri("/Users/me/main.shade"), "file:///Users/me/main.shade");
    EXPECT_EQ(get_uri("/a b/é€.shade"), "file:///a%20b/%C3%A9%E2%82%AC.shade");
    EXPECT_EQ(get_uri("/Az09-._~"), "file:///Az09-._~");
    EXPECT_EQ(get_uri("/100%#?+:@&="), "file:///100%25%23%3F%2B%3A%40%26%3D");
    EXPECT_EQ(get_uri("//server/share/a b"), "file://server/share/a%20b");
}

TEST(document_uri, path_stays_the_same_after_both_conversions) {
    const std::string_view paths[] = {"/", "/a b/100%41.shade", "/é€😀/#?;", "//server/share/a", "/a//b/"};

    for (const auto path : paths) {
        EXPECT_EQ(get_path(get_uri(path)), path);
    }
}

#ifdef PLATFORM_WINDOWS
TEST(document_uri, drive) {
    EXPECT_EQ(get_path("file:///c%3A/a"), "c:/a");
    EXPECT_EQ(get_path("file:///c:/a"), "c:/a");
    EXPECT_EQ(get_path("file:///C%3a/a"), "C:/a");
    EXPECT_EQ(get_uri("c:/a b"), "file:///c%3A/a%20b");
    EXPECT_EQ(get_uri("c:\\a\\b"), "file:///c%3A/a/b");
    EXPECT_EQ(get_uri("\\\\server\\share\\a"), "file://server/share/a");
}
#else
TEST(document_uri, characters_that_only_windows_uses) {
    EXPECT_EQ(get_path("file:///c%3A/a"), "/c:/a");
    EXPECT_EQ(get_path("file:///a%5Cb"), "/a\\b");
    EXPECT_EQ(get_uri("/a\\b"), "file:///a%5Cb");
}
#endif
