//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/features/completion_list.hpp>
#include <integrations/lsp/features/diagnostic_reporter.hpp>
#include <integrations/lsp/features/document_outline.hpp>
#include <integrations/lsp/features/signature_help.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "marked_program.hpp"

using namespace shade;

namespace {
    using files = std::map<std::string, std::string>;

    std::string describe(const std::vector<outline_item> &items) {
        std::string text;

        for (const auto &item : items) {
            text += std::format("{}{} {}", text.empty() ? "" : ", ", item.name, marked_program::describe(item.range));

            if (!item.children.empty()) {
                text += " (" + describe(item.children) + ")";
            }
        }

        return text;
    }

    std::string outline(const files &sources, const std::string_view file = "main.shade") {
        marked_program program(sources);

        return describe(document_outline::get(program.get_analysis(), program.get_path(file)));
    }

    /// Without the primitive types, which are always there in a list with everything.
    std::string complete(const std::string &source) {
        marked_program program(source);
        std::string text;

        for (const auto &item : completion_list::get(program.get_analysis(), program.get_cursor())) {
            if (item.name != item.detail) {
                text += (text.empty() ? "" : ", ") + item.detail;
            }
        }

        return text;
    }

    std::string sign(const std::string &source) {
        marked_program program(source);
        const auto list = signature_help::get(program.get_analysis(), program.get_cursor());

        if (!list) {
            return "nothing";
        }

        std::string text;

        for (const auto &signature : list->signatures) {
            text += signature.text + "; ";
        }

        return text + std::format("{} {}", list->active_signature, list->active_parameter);
    }

    std::string describe(const std::vector<file_diagnostics> &files) {
        std::string text;

        for (const auto &[path, diagnostics] : files) {
            text += path.filename().string() + ":";

            for (const auto &diagnostic : diagnostics) {
                text += std::format(" {}{}", diagnostic.severity == editor_severity::warning ? "warning " : "", marked_program::describe(diagnostic.range));

                if (diagnostic.related) {
                    text += std::format(" [{} {}]", diagnostic.related->message, marked_program::describe(diagnostic.related->place));
                }
            }

            text += "\n";
        }

        return text;
    }

    std::shared_ptr<program_analysis> analyze(const source_folder &folder, const std::string_view name) {
        compile_options options;
        options.stops_after_analysis = true;

        return std::make_shared<program_analysis>(folder.get(name), options);
    }
}

TEST(document_outline, all_definitions) {
    EXPECT_EQ(outline({{"main.shade", "i32 a = 1;\nmodule m {\n    struct point { i32 x; func get() -> i32 { return x; } }\n    enum color { red }\n}\nfunc f() { i32 b = 1; }"}}),
              "a 0:4-0:5, m 1:0-4:1 (point 2:4-2:59 (x 2:23-2:24, get 2:26-2:57), color 3:4-3:22 (red 3:17-3:20)), f 5:0-5:23");
}

TEST(document_outline, aliases) {
    EXPECT_EQ(outline({{"main.shade", "@alias(u32[2])\nstruct pair { u32 x; u32 y; }"}}), "pair 0:0-1:29 (x 1:18-1:19, y 1:25-1:26)");
}

TEST(document_outline, kinds_and_names) {
    marked_program program("struct point { i32 x; constructor() { } func get() { } }");
    const auto items = document_outline::get(program.get_analysis(), program.get_path("main.shade"));

    ASSERT_EQ(items.size(), 1);
    EXPECT_EQ(items.front().kind, outline_kind::struct_type);
    EXPECT_EQ(marked_program::describe(items.front().name_range), "0:7-0:12");
    ASSERT_EQ(items.front().children.size(), 3);
    EXPECT_EQ(items.front().children[0].kind, outline_kind::field);
    EXPECT_EQ(items.front().children[0].detail, "i32 x");
    EXPECT_EQ(items.front().children[1].kind, outline_kind::constructor);
    EXPECT_EQ(items.front().children[1].name, "constructor");
    EXPECT_EQ(items.front().children[2].kind, outline_kind::method);
}

TEST(document_outline, parts_of_a_module) {
    EXPECT_EQ(outline({{"main.shade", "module m { func f() { } }\nmodule m { func g() { } }"}}), "m 0:0-0:25 (f 0:11-0:23), m 1:0-1:25 (g 1:11-1:23)");
}

TEST(document_outline, no_instances_and_blocks) {
    EXPECT_EQ(outline({{"main.shade", "struct box<T> { T value; }\nif (true) { box<i32> b; }"}}), "box 0:0-0:26 (value 0:18-0:23)");
}

TEST(document_outline, imported_files) {
    const files sources = {{"main.shade", "module m {\n    import \"a.shade\";\n    func f() { }\n}"}, {"a.shade", "func g() { }"}};

    EXPECT_EQ(outline(sources), "m 0:0-3:1 (f 2:4-2:16)");
    EXPECT_EQ(outline(sources, "a.shade"), "g 0:0-0:12");
}

//the protocol has no range over two files
TEST(document_outline, definition_that_ends_in_another_file) {
    const files sources = {{"main.shade", "import \"a.shade\";\n}"}, {"a.shade", "func g() {\n// end"}};

    EXPECT_EQ(outline(sources, "a.shade"), "g 0:0-1:6");
}

TEST(completion_list, members) {
    const std::string point = "struct point { i32 x; private i32 y; constructor() { } func get() -> i32 { return y; } }\n";

    EXPECT_EQ(complete(point + "func f(point p) { p.§ }"), "i32 x, func point::get() -> i32");
    EXPECT_EQ(complete(point + "func f(point p) { p.ge§ }"), "i32 x, func point::get() -> i32");
    EXPECT_EQ(complete(point + "func f(point[] p) { p.§ }"), "");
    EXPECT_EQ(complete("struct point { i32 x; private i32 y; func get() { this.§ } }"), "i32 x, private i32 y, func point::get()");
}

TEST(completion_list, members_of_an_alias) {
    EXPECT_EQ(complete("@alias(u32[2]) struct pair { u32 x; u32 y; func get() -> u32 { return x; } }\nfunc f(pair p) { p.§ }"), "u32 x, u32 y, func pair::get() -> u32");
    EXPECT_EQ(complete("@alias(simd128<T>) struct two<T> { T x; T y; }\nfunc f(two<f64> v) { v.§ }"), "f64 x, f64 y");
}

TEST(completion_list, paths) {
    EXPECT_EQ(complete("module m { i32 a = 1; private i32 b = 1; func f() { } struct s { } module n { } }\nm::§"), "i32 a, func m::f(), struct m::s, module m::n");
    EXPECT_EQ(complete("enum color { red, green }\nfunc f() { color::§ }"), "color::red = 0, color::green = 1");
    EXPECT_EQ(complete("module m { i32 a = 1; func f() { ::§ } }"), "module m");
    EXPECT_EQ(complete("module m { i32 a = 1; }\nm:§"), "");
}

TEST(completion_list, everything) {
    EXPECT_EQ(complete("i32 a = 1;\nmodule m { i32 b = 1; func f(i32 c) { i32 d = 1; § i32 e = 1; } }"), "i32 d, i32 c, i32 b, func m::f(i32 c), i32 a, module m");
    EXPECT_EQ(complete("struct s { private i32 x; func f() { § } }"), "private i32 x, func s::f(), struct s");
}

//only the nearest one can be used by its name
TEST(completion_list, hidden_names) {
    EXPECT_EQ(complete("i32 a = 1;\nmodule m { u8 a = 1; func f() { § } }"), "u8 a, func m::f(), module m");
    EXPECT_EQ(complete("func f(i32 a) { }\nfunc f(string a) { }\n§"), "func f(i32 a), func f(string a)");
}

TEST(completion_list, comments_and_strings) {
    EXPECT_EQ(complete("i32 a = 1; // §"), "");
    EXPECT_EQ(complete("string a = \"§\";"), "");
}

TEST(signature_help, active_parameter) {
    const std::string function = "func f(i32 a, i32 b) -> i32 { return a; }\n";

    EXPECT_EQ(sign(function + "f(§"), "func f(i32 a, i32 b) -> i32; 0 0");
    EXPECT_EQ(sign(function + "f(1, §"), "func f(i32 a, i32 b) -> i32; 0 1");
    EXPECT_EQ(sign(function + "f(f(1, 2), §);"), "func f(i32 a, i32 b) -> i32; 0 1");
    EXPECT_EQ(sign(function + "f(1, f(§));"), "func f(i32 a, i32 b) -> i32; 0 0");
    EXPECT_EQ(sign(function + "f(1, 2)§;"), "nothing");
}

TEST(signature_help, several_definitions) {
    EXPECT_EQ(sign("func f() { }\nfunc f(i32 a) { }\nf(§);"), "func f(); func f(i32 a); 1 0");
    EXPECT_EQ(sign("func f(i32 a) { }\nfunc f(i32 a, i32 b) { }\nf(1, §);"), "func f(i32 a); func f(i32 a, i32 b); 1 1");
}

TEST(signature_help, constructors) {
    EXPECT_EQ(sign("struct point { constructor(i32 a) { } }\nfunc f() { point(§); }"), "point::constructor(i32 a); 0 0");
}

TEST(signature_help, no_call) {
    EXPECT_EQ(sign("func f(§i32 a) { }"), "nothing");
    EXPECT_EQ(sign("func f() { if (§true) { } }"), "nothing");
}

TEST(diagnostic_reporter, places) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\";\nfunc f() { unknown(); }");
    folder.add("a.shade", "func g() -> i32 { return other; }");
    diagnostic_reporter reporter;

    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "a.shade: 0:25-0:30\nmain.shade: 1:11-1:18\n");
}

//the editor only removes them for an empty list
TEST(diagnostic_reporter, clears_once) {
    const source_folder folder;
    folder.add("main.shade", "func f() { unknown(); }");
    diagnostic_reporter reporter;

    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "main.shade: 0:11-0:18\n");
    folder.add("main.shade", "func f() { }");
    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "main.shade:\n");
    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "");
}

TEST(diagnostic_reporter, joins_programs) {
    const source_folder folder;
    folder.add("a.shade", "import \"c.shade\";");
    folder.add("b.shade", "import \"c.shade\";\nfunc f() { unknown(); }");
    folder.add("c.shade", "func g() { unknown(); }");
    diagnostic_reporter reporter;

    EXPECT_EQ(describe(reporter.update({analyze(folder, "a.shade"), analyze(folder, "b.shade")})), "b.shade: 1:11-1:18\nc.shade: 0:11-0:18\n");
}

TEST(diagnostic_reporter, main_file_that_cannot_be_read) {
    const source_folder folder;
    diagnostic_reporter reporter;

    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "main.shade: 0:0-0:1\n");
}

TEST(diagnostic_reporter, generic_code) {
    const source_folder folder;
    folder.add("main.shade", "func same<T>(T a) -> i32 { return a.size; }\nsame<i32>(1);");
    diagnostic_reporter reporter;

    EXPECT_EQ(describe(reporter.update({analyze(folder, "main.shade")})), "main.shade: 1:0-1:4 [In the generic code. main.shade 0:35-0:36]\n");
}
