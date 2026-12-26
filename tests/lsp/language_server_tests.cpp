//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/language_server.hpp>

#include <string>

#include <gtest/gtest.h>
#include <vendor/nlohmann/json.hpp>

#include "editor_session.hpp"

namespace {
    /// The name of the file, the version, and the places of its errors.
    std::string describe(const nlohmann::json &notification) {
        if (!notification.is_object() || notification.at("method") != "textDocument/publishDiagnostics") {
            return notification.dump();
        }

        const auto &params = notification.at("params");
        const auto uri = params.at("uri").get<std::string>();
        auto text = uri.substr(uri.rfind('/') + 1) + (params.contains("version") ? " " + params.at("version").dump() : "") + ":";

        for (const auto &diagnostic : params.at("diagnostics")) {
            const auto &start = diagnostic.at("range").at("start");
            text += " " + start.at("line").dump() + ":" + start.at("character").dump();
        }

        return text;
    }
}

TEST(language_server, start_and_stop) {
    editor_session session;

    const int exit_code = session.run([](editor_session &editor) {
        const auto answer = editor.request("initialize");
        EXPECT_EQ(answer.at("jsonrpc"), "2.0");
        EXPECT_EQ(answer.at("id"), 1);
        EXPECT_EQ(answer.at("result").at("capabilities").at("hoverProvider"), true);
        EXPECT_EQ(editor.request("shutdown").at("result"), nullptr);
        EXPECT_EQ(editor.request("textDocument/hover").at("error").at("code"), -32600);
        editor.notify("exit");
        //the server must also stop if the editor keeps the stream open
        EXPECT_EQ(editor.receive(), "closed");
    });

    EXPECT_EQ(exit_code, 0);
}

TEST(language_server, exit_without_shutdown) {
    editor_session session;

    EXPECT_EQ(session.run([](editor_session &editor) { editor.notify("exit"); }), 1);
}

TEST(language_server, end_of_the_input) {
    editor_session session;

    EXPECT_EQ(session.run([](editor_session &editor) { editor.initialize(); }), 1);
}

TEST(language_server, messages_that_cannot_be_used) {
    editor_session session;

    session.run([](editor_session &editor) {
        EXPECT_EQ(editor.request("textDocument/hover").at("error").at("code"), -32002);
        editor.initialize();
        editor.send("{ no json");
        EXPECT_EQ(editor.receive().at("error").at("code"), -32700);
        editor.send("[1]");
        EXPECT_EQ(editor.receive().at("error").at("code"), -32600);
        EXPECT_EQ(editor.request("textDocument/unknown").at("error").at("code"), -32601);
        //without an answer
        editor.notify("unknown");
        editor.notify("textDocument/didOpen", {{"textDocument", 5}});
        editor.notify("textDocument/didChange", {{"contentChanges", {1, 2}}});
        editor.notify("workspace/didChangeWatchedFiles", {{"changes", "text"}});
        EXPECT_EQ(editor.request("textDocument/hover", {{"textDocument", nullptr}, {"position", "here"}}).at("result"), nullptr);
        editor.stop();
    });
}

TEST(language_server, errors_appear_and_disappear) {
    editor_session session;

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "func f() {\n    unknown();\n}");
        EXPECT_EQ(describe(editor.receive_notification()), "a.shade 1: 1:4");
        editor.change("a.shade", "func f() {\n}", 2);
        EXPECT_EQ(describe(editor.receive_notification()), "a.shade 2:");
        editor.stop();
    });
}

//only the last of a series of changes counts
TEST(language_server, waits_for_the_last_change) {
    editor_session session;

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "unknown();");

        for (int version = 2; version < 20; ++version) {
            editor.change("a.shade", "\nunknown();", version);
        }

        EXPECT_EQ(describe(editor.receive_notification()), "a.shade 19: 1:0");
        editor.stop();
    });
}

TEST(language_server, errors_in_an_imported_file) {
    editor_session session;
    session.folder.add("b.shade", "func g() {\n    unknown();\n}");

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "import \"b.shade\";");
        EXPECT_EQ(describe(editor.receive_notification()), "b.shade: 1:4");
        editor.folder.add("b.shade", "func g() { }");
        editor.notify("workspace/didChangeWatchedFiles", {{"changes", {{{"uri", editor.get_uri("b.shade")}, {"type", 2}}}}});
        EXPECT_EQ(describe(editor.receive_notification()), "b.shade:");
        editor.stop();
    });
}

TEST(language_server, closing_a_file_removes_its_errors) {
    editor_session session;

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "unknown();");
        EXPECT_EQ(describe(editor.receive_notification()), "a.shade 1: 0:0");
        editor.close("a.shade");
        EXPECT_EQ(describe(editor.receive_notification()), "a.shade:");
        editor.stop();
    });
}

TEST(language_server, settings) {
    editor_session session;
    session.folder.add("first/a.shade", "");
    session.folder.add("second/b.shade", "");

    session.run([](editor_session &editor) {
        editor.initialize({{"libFolder", "first"}});
        editor.open("main.shade", "import \"$lib/a.shade\";\nimport \"$lib/b.shade\";");
        EXPECT_EQ(describe(editor.receive_notification()), "main.shade 1: 1:7");
        editor.notify("workspace/didChangeConfiguration", {{"settings", {{"libFolder", "second"}}}});
        EXPECT_EQ(describe(editor.receive_notification()), "main.shade 1: 0:7");
        editor.stop();
    });
}

//the answer always fits the text in the editor, so it does not wait for the errors
TEST(language_server, answers) {
    editor_session session;

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "func add(i32 a) -> i32 { return a; }\nadd(1);");

        const auto places = editor.ask("textDocument/definition", "a.shade", 1, 1);
        ASSERT_EQ(places.size(), 1);
        EXPECT_EQ(places[0].at("uri"), editor.get_uri("a.shade"));
        EXPECT_EQ(places[0].at("range").at("start").at("character"), 5);
        EXPECT_NE(editor.ask("textDocument/hover", "a.shade", 1, 1).dump().find("func add(i32 a) -> i32"), std::string::npos);
        EXPECT_EQ(editor.ask("textDocument/documentSymbol", "a.shade", 0, 0)[0].at("name"), "add");
        EXPECT_NE(editor.ask("textDocument/completion", "a.shade", 1, 0).dump().find("\"add\""), std::string::npos);
        EXPECT_EQ(editor.ask("textDocument/signatureHelp", "a.shade", 1, 4).at("signatures").size(), 1);
        EXPECT_EQ(editor.ask("textDocument/hover", "a.shade", 0, 23), nullptr);
        EXPECT_EQ(editor.ask("textDocument/hover", "unknown.shade", 0, 0), nullptr);

        editor.change("a.shade", "\nfunc add(i32 a) { }\nadd(1);", 2);
        EXPECT_EQ(editor.ask("textDocument/definition", "a.shade", 2, 1)[0].at("range").at("start").at("line"), 1);
        editor.stop();
    });
}

TEST(language_server, answers_with_the_last_correct_analysis) {
    editor_session session;

    session.run([](editor_session &editor) {
        editor.initialize();
        editor.open("a.shade", "struct point { i32 x; }\nfunc f(point p) {\n    p.x = 1;\n}\nfunc g() { }");
        EXPECT_EQ(editor.ask("textDocument/definition", "a.shade", 4, 5).size(), 1);

        //everything from `f` on is missing in the new analysis
        editor.change("a.shade", "struct point { i32 x; }\nfunc f(point p) {\n    p.x = 1;\n\nfunc g() { }", 2);
        EXPECT_EQ(editor.ask("textDocument/definition", "a.shade", 2, 6).size(), 1);
        EXPECT_EQ(editor.ask("textDocument/definition", "a.shade", 4, 5).size(), 1);

        //the parser does not run at all
        editor.change("a.shade", "import \"missing.shade\"; struct point { i32 x; }\nfunc f(point p) {\n    p.x = 1;\n}\nfunc g() { }", 3);
        EXPECT_EQ(editor.ask("textDocument/definition", "a.shade", 2, 6).size(), 1);
        EXPECT_FALSE(editor.ask("textDocument/documentSymbol", "a.shade", 0, 0).empty());
        EXPECT_NE(editor.ask("textDocument/completion", "a.shade", 4, 0).dump().find("\"point\""), std::string::npos);
        editor.stop();
    });
}
