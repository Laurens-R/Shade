//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/program_list.hpp>

#include <filesystem>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <integrations/lsp/document_uri.hpp>
#include <integrations/lsp/open_documents.hpp>

#include "../source/source_folder.hpp"

using namespace shade;

namespace {
    class editor_files {
        public:
            source_folder folder;
            open_documents documents;
            program_list programs{documents, {}};

            [[nodiscard]] std::string get_uri(const std::string_view name) const {
                return document_uri::get_uri(folder.get(name));
            }

            void open(const std::string_view name, const std::string_view text) {
                //an import is only found if the file is also on the disk
                if (!std::filesystem::exists(folder.get(name))) {
                    folder.add(name, "");
                }

                programs.mark(*documents.set(get_uri(name), 1, cstring(text)));
            }

            void close(const std::string_view name) {
                programs.mark(*documents.close(get_uri(name)));
            }
    };
}

TEST(open_documents, uses_the_uri_of_the_editor) {
    const source_folder folder;
    folder.add("a b.shade", "");
    open_documents documents;
    //another spelling than the server would use
    const auto uri = "file://" + folder.get("a%20b%2Eshade").string();

    EXPECT_EQ(documents.set(uri, 3, "text"), folder.get("a b.shade"));
    EXPECT_EQ(documents.get_uri(folder.get("a b.shade")), uri);
    ASSERT_NE(documents.find(folder.get("a b.shade")), nullptr);
    EXPECT_EQ(documents.find(folder.get("a b.shade"))->version, 3);
    EXPECT_EQ(documents.get_texts().size(), 1);

    EXPECT_EQ(documents.close(uri), folder.get("a b.shade"));
    EXPECT_EQ(documents.close(uri), std::nullopt);
    EXPECT_EQ(documents.find(folder.get("a b.shade")), nullptr);
}

TEST(open_documents, text_without_a_file) {
    open_documents documents;

    EXPECT_EQ(documents.set("untitled:Untitled-1", 1, "text"), std::nullopt);
    EXPECT_TRUE(documents.get_all().empty());
}

TEST(program_list, open_file_is_a_program) {
    editor_files files;
    files.open("a.shade", "func f() { }");
    EXPECT_TRUE(files.programs.must_be_analyzed());

    files.programs.analyze_all();
    EXPECT_FALSE(files.programs.must_be_analyzed());
    EXPECT_EQ(files.programs.get_last_analyses().size(), 1);

    files.close("a.shade");
    EXPECT_TRUE(files.programs.must_be_analyzed());
    files.programs.analyze_all();
    EXPECT_TRUE(files.programs.get_last_analyses().empty());
}

//the order in which the files are opened makes no difference
TEST(program_list, imported_file_has_no_program) {
    editor_files files;
    files.open("a.shade", "func f() { }");
    files.programs.analyze_all();
    files.open("b.shade", "import \"a.shade\";");
    files.programs.analyze_all();

    ASSERT_EQ(files.programs.get_last_analyses().size(), 1);
    EXPECT_TRUE(files.programs.get_last_analyses().front()->contains(files.folder.get("b.shade")));

    files.open("b.shade", "");
    files.programs.analyze_all();
    EXPECT_EQ(files.programs.get_last_analyses().size(), 2);
}

//the same as for `shade`
TEST(program_list, project_folder) {
    editor_files files;
    files.folder.add("source/shapes/b.shade", "");
    files.folder.add("source/shapes/a.shade", "import \"$project/shapes/b.shade\";");
    files.open("source/main.shade", "import \"shapes/a.shade\";");
    files.programs.analyze_all();
    EXPECT_TRUE(files.programs.get_last_analyses().front()->get_errors().empty());
}

TEST(program_list, lib_folder) {
    editor_files files;
    files.folder.add("library/a.shade", "");
    files.open("main.shade", "import \"$lib/a.shade\";");
    files.programs.analyze_all();
    EXPECT_FALSE(files.programs.get_last_analyses().front()->get_errors().empty());

    files.programs.set_settings({.lib_folder = files.folder.get("library")});
    files.programs.analyze_all();
    EXPECT_TRUE(files.programs.get_last_analyses().front()->get_errors().empty());
}

TEST(program_list, keeps_the_last_correct_analysis) {
    editor_files files;
    files.open("a.shade", "func f() { }");
    EXPECT_EQ(files.programs.find(files.folder.get("a.shade")).size(), 1);

    files.open("a.shade", "func f() { }\nfunc g() {");
    const auto analyses = files.programs.find(files.folder.get("a.shade"));
    ASSERT_EQ(analyses.size(), 2);
    EXPECT_FALSE(analyses[0]->get_errors().empty());
    EXPECT_TRUE(analyses[1]->get_errors().empty());
}

//nothing can be found in the new one
TEST(program_list, analysis_without_definitions) {
    editor_files files;
    files.open("a.shade", "func f() { }");
    files.programs.analyze_all();
    files.open("a.shade", "import \"missing.shade\";\nfunc f() { }");

    const auto analyses = files.programs.find(files.folder.get("a.shade"));
    ASSERT_EQ(analyses.size(), 1);
    EXPECT_TRUE(analyses.front()->get_errors().empty());
    EXPECT_FALSE(files.programs.get_last_analyses().front()->get_errors().empty());
}

//the program does not contain the file yet
TEST(program_list, imported_file_that_appears) {
    editor_files files;
    files.open("a.shade", "import \"b.shade\";");
    files.programs.analyze_all();
    EXPECT_FALSE(files.programs.get_last_analyses().front()->get_errors().empty());

    files.folder.add("b.shade", "");
    files.programs.mark(files.folder.get("b.shade"));
    files.programs.analyze_all();
    EXPECT_TRUE(files.programs.get_last_analyses().front()->get_errors().empty());
}

TEST(program_list, unknown_file) {
    editor_files files;

    EXPECT_TRUE(files.programs.find(files.folder.get("a.shade")).empty());
    EXPECT_FALSE(files.programs.must_be_analyzed());
}
