//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include <integrations/lsp/editor_types.hpp>
#include <integrations/lsp/protocol_conversion.hpp>
#include <vendor/nlohmann/json.hpp>

namespace {
    using nlohmann::json;
    using shade::protocol_conversion;

    constexpr shade::editor_range first_range = {.start = {.line = 1, .character = 2}, .end = {.line = 3, .character = 4}};
    constexpr shade::editor_range second_range = {.start = {.line = 5, .character = 6}, .end = {.line = 5, .character = 8}};

    const json first_range_json = json::parse(R"({"start": {"line": 1, "character": 2}, "end": {"line": 3, "character": 4}})");
    const json second_range_json = json::parse(R"({"start": {"line": 5, "character": 6}, "end": {"line": 5, "character": 8}})");

    /// Not a real URI, so that a test sees that the function is used.
    std::string get_uri(const std::filesystem::path &path) {
        return "uri of " + path.generic_string();
    }

    std::optional<shade::editor_position> get_position(const char *const params) {
        return protocol_conversion::get_position(json::parse(params));
    }

    shade::server_settings get_settings(const char *const value) {
        return protocol_conversion::get_settings(json::parse(value), "/work");
    }
}

TEST(protocol_conversion, position_and_range) {
    EXPECT_EQ(protocol_conversion::from_position({.line = 7, .character = 9}), json::parse(R"({"line": 7, "character": 9})"));
    EXPECT_EQ(protocol_conversion::from_position({.line = std::numeric_limits<uint32_t>::max()}), json::parse(R"({"line": 4294967295, "character": 0})"));
    EXPECT_EQ(protocol_conversion::from_range(first_range), first_range_json);
}

TEST(protocol_conversion, location) {
    const json expected = {{"uri", "uri of /a.shade"}, {"range", first_range_json}};

    EXPECT_EQ(protocol_conversion::from_location({.path = "/a.shade", .range = first_range}, get_uri), expected);
}

TEST(protocol_conversion, diagnostics) {
    const shade::file_diagnostics diagnostics = {
        .path = "/a.shade",
        .diagnostics = {
            {.range = first_range, .severity = shade::editor_severity::error, .message = "wrong", .related = shade::related_place{.place = {.path = "/b.shade", .range = second_range}, .message = "In the generic code."}},
            {.range = second_range, .severity = shade::editor_severity::warning, .message = "strange", .related = std::nullopt}
        }
    };
    const json expected = {
        {"uri", "uri of /a.shade"},
        {"version", 12},
        {"diagnostics", json::array({
            {{"range", first_range_json}, {"severity", 1}, {"source", "shade"}, {"message", "wrong"}, {"relatedInformation", json::array({
                {{"location", {{"uri", "uri of /b.shade"}, {"range", second_range_json}}}, {"message", "In the generic code."}}
            })}},
            {{"range", second_range_json}, {"severity", 2}, {"source", "shade"}, {"message", "strange"}}
        })}
    };

    EXPECT_EQ(protocol_conversion::from_diagnostics(diagnostics, get_uri, 12), expected);
}

TEST(protocol_conversion, file_without_diagnostics_or_version) {
    //the editor only removes the old ones for an empty list, and not for `null`
    EXPECT_EQ(protocol_conversion::from_diagnostics({.path = "/a.shade", .diagnostics = {}}, get_uri, std::nullopt), json::parse(R"({"uri": "uri of /a.shade", "diagnostics": []})"));
}

TEST(protocol_conversion, outline) {
    const shade::outline_item field = {.name = "x", .detail = "i32 x", .kind = shade::outline_kind::field, .range = second_range, .name_range = second_range, .children = {}};
    const shade::outline_item type = {.name = "point", .detail = "", .kind = shade::outline_kind::struct_type, .range = first_range, .name_range = second_range, .children = {field}};
    const json expected = json::array({
        {{"name", "point"}, {"detail", ""}, {"kind", 23}, {"range", first_range_json}, {"selectionRange", second_range_json}, {"children", json::array({
            {{"name", "x"}, {"detail", "i32 x"}, {"kind", 8}, {"range", second_range_json}, {"selectionRange", second_range_json}, {"children", json::array()}}
        })}}
    });

    EXPECT_EQ(protocol_conversion::from_outline({type}), expected);
    EXPECT_EQ(protocol_conversion::from_outline({}), json::array());
}

TEST(protocol_conversion, hover) {
    const json expected = {{"contents", {{"kind", "markdown"}, {"value", "```shade\nfunc a()\nfunc a(i32 b)\n```"}}}, {"range", first_range_json}};

    EXPECT_EQ(protocol_conversion::from_hover("func a()\nfunc a(i32 b)", first_range), expected);
}

TEST(protocol_conversion, completion) {
    const auto result = protocol_conversion::from_completion({{.name = "x", .kind = shade::completion_kind::field, .detail = "i32 x"}, {.name = "m", .kind = shade::completion_kind::module_definition, .detail = "module m"}});

    EXPECT_EQ(result, json::parse(R"([{"label": "x", "kind": 5, "detail": "i32 x"}, {"label": "m", "kind": 9, "detail": "module m"}])"));
    EXPECT_EQ(protocol_conversion::from_completion({}), json::array());
}

TEST(protocol_conversion, signatures) {
    const shade::signature_list list = {
        .signatures = {{.text = "func a()", .parameters = {}}, {.text = "func a(i32 b, i32 c)", .parameters = {"i32 b", "i32 c"}}},
        .active_signature = 1,
        .active_parameter = 1
    };
    const auto expected = json::parse(R"json({
        "signatures": [
            {"label": "func a()", "parameters": []},
            {"label": "func a(i32 b, i32 c)", "parameters": [{"label": "i32 b"}, {"label": "i32 c"}]}
        ],
        "activeSignature": 1,
        "activeParameter": 1
    })json");

    EXPECT_EQ(protocol_conversion::from_signatures(list), expected);
    EXPECT_EQ(protocol_conversion::from_signatures({}), nullptr);
}

TEST(protocol_conversion, reads_a_position) {
    EXPECT_EQ(get_position(R"({"position": {"line": 3, "character": 14}, "other": 1})"), (shade::editor_position{.line = 3, .character = 14}));
    EXPECT_EQ(get_position(R"({"position": {"line": 4294967295, "character": 0}})"), (shade::editor_position{.line = std::numeric_limits<uint32_t>::max(), .character = 0}));
    EXPECT_EQ(protocol_conversion::get_position({{"position", protocol_conversion::from_position(first_range.end)}}), first_range.end);
}

TEST(protocol_conversion, position_with_a_wrong_shape) {
    const char *const all_params[] = {
        "null",
        "1",
        "\"position\"",
        "[]",
        "[\"position\"]",
        "{}",
        R"({"position": null})",
        R"({"position": [1, 2]})",
        R"({"position": {"line": 1}})",
        R"({"position": {"character": 1}})",
        R"({"position": {"line": "1", "character": 1}})",
        R"({"position": {"line": 1, "character": null}})",
        R"({"position": {"line": 1.5, "character": 1}})",
        R"({"position": {"line": true, "character": 1}})",
        R"({"position": {"line": -1, "character": 1}})",
        R"({"position": {"line": 4294967296, "character": 1}})",
        R"({"position": {"line": 18446744073709551615, "character": 1}})"
    };

    for (const auto *const params : all_params) {
        EXPECT_EQ(get_position(params), std::nullopt) << params;
    }
}

TEST(protocol_conversion, settings_are_relative_to_the_workspace_folder) {
    const auto settings = get_settings(R"({"libFolder": "../é/lib", "other": 1})");

    EXPECT_EQ(settings.lib_folder, std::filesystem::path(u8"/work/../é/lib"));
}

TEST(protocol_conversion, absolute_settings) {
    const auto lib_folder = std::filesystem::absolute("lib");
    const auto settings = protocol_conversion::get_settings({{"libFolder", lib_folder.string()}}, "/work");

    EXPECT_EQ(settings.lib_folder, lib_folder);
}

TEST(protocol_conversion, settings_that_count_as_left_out) {
    const char *const values[] = {
        "null",
        "1",
        "\"libFolder\"",
        "[\"libFolder\"]",
        "{}",
        R"({"libFolder": ""})",
        R"({"libFolder": 1})",
        R"({"libFolder": {"a": "b"}})"
    };

    for (const auto *const value : values) {
        const auto settings = get_settings(value);

        EXPECT_TRUE(settings.lib_folder.empty()) << value;
    }
}

TEST(protocol_conversion, capabilities) {
    const auto expected = json::parse(R"json({
        "capabilities": {
            "textDocumentSync": {"openClose": true, "change": 1},
            "documentSymbolProvider": true,
            "definitionProvider": true,
            "hoverProvider": true,
            "completionProvider": {"triggerCharacters": [".", ":"]},
            "signatureHelpProvider": {"triggerCharacters": ["(", ","]}
        },
        "serverInfo": {"name": "shade-lsp"}
    })json");

    EXPECT_EQ(protocol_conversion::get_capabilities(), expected);
}
