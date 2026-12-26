//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_options.hpp>
#include <integrations/lsp/features/completion_list.hpp>
#include <integrations/lsp/features/definition_lookup.hpp>
#include <integrations/lsp/features/document_outline.hpp>
#include <integrations/lsp/features/hover_text.hpp>
#include <integrations/lsp/features/signature_help.hpp>
#include <integrations/lsp/program_analysis.hpp>
#include <integrations/lsp/source_text.hpp>

using namespace shade;

namespace {
    constexpr size_t cut_count = 48;

    std::string read(const std::filesystem::path &path) {
        std::ifstream file(path, std::ios::binary);

        return std::string(std::istreambuf_iterator(file), {});
    }

    /// Asks everything at the end of the text, where the user is typing.
    void ask_everything(const std::filesystem::path &path, const std::string &text) {
        compile_options options;
        options.stops_after_analysis = true;
        options.open_files.emplace(path.native(), cstring(text));
        program_analysis analysis(path, options);
        const source_text source{cstring(text)};
        const editor_cursor cursor = {.path = path, .text = source, .position = source.get_end()};

        static_cast<void>(completion_list::get(analysis, cursor));
        static_cast<void>(definition_lookup::find_places(analysis, cursor));
        static_cast<void>(document_outline::get(analysis, path));
        static_cast<void>(hover_text::get(analysis, cursor));
        static_cast<void>(signature_help::get(analysis, cursor));

        for (const auto &error : analysis.get_errors()) {
            static_cast<void>(analysis.get_token_place(error.position));
        }
    }
}

//the text in an editor is incomplete most of the time, and a mistake in the compiler would then end the server
class half_typed_program : public testing::TestWithParam<size_t> {
};

TEST_P(half_typed_program, gives_no_exception) {
    const size_t cut = GetParam();

    for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::path(SHADE_TEST_PROGRAMS_FOLDER) / "large_program" / "written")) {
        const auto path = std::filesystem::canonical(entry.path());
        const auto text = read(path);
        const auto length = text.length() * (cut + 1) / cut_count;

        //also just after a symbol, which is where most mistakes are
        for (const auto end : {length, text.find('.', length), text.find('(', length), text.find('<', length), text.find('{', length), text.find(':', length)}) {
            if (end != std::string::npos) {
                const auto part = text.substr(0, end + 1);
                EXPECT_NO_THROW(ask_everything(path, part)) << std::format("{} up to {}", path.filename().string(), end + 1);
            }
        }
    }
}

//each one by itself, so that they can run at the same time
INSTANTIATE_TEST_SUITE_P(cuts, half_typed_program, testing::Range<size_t>(0, cut_count));
