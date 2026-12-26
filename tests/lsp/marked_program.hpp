//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TESTS_MARKED_PROGRAM_HPP
#define SHADE_TESTS_MARKED_PROGRAM_HPP

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <integrations/lsp/editor_cursor.hpp>
#include <integrations/lsp/editor_types.hpp>
#include <integrations/lsp/program_analysis.hpp>
#include <integrations/lsp/source_text.hpp>
#include <shared/utils/cstring.hpp>

#include "../source/source_folder.hpp"

/// A program that is analyzed, of which one file has the mark `§` at the place of the cursor. The first one in the alphabet is not special: the main file is always `main.shade`.
class marked_program {
    private:
        static constexpr std::string_view p_mark = "§";

        source_folder p_folder;
        std::string p_marked_file = "main.shade";
        std::optional<shade::source_text> p_text;
        shade::editor_position p_position;
        std::optional<shade::program_analysis> p_analysis;

        void add(const std::string &name, std::string text) {
            if (const auto offset = text.find(p_mark); offset != std::string::npos) {
                text.erase(offset, p_mark.length());
                p_marked_file = name;
                p_text.emplace(shade::cstring(text));
                const auto before = std::string_view(text).substr(0, offset);
                const auto line = static_cast<uint32_t>(std::ranges::count(before, '\n') + 1);
                const auto line_start = before.rfind('\n') + 1;
                p_position = p_text->get_editor_position({.line = line, .column = static_cast<uint32_t>(offset - line_start + 1)});
            }

            p_folder.add(name, text);
        }

    public:
        explicit marked_program(const std::string &source) : marked_program(std::map<std::string, std::string>{{"main.shade", source}}) {
        }

        explicit marked_program(const std::map<std::string, std::string> &files) {
            for (const auto &[name, text] : files) {
                add(name, text);
            }

            shade::compile_options options;
            options.stops_after_analysis = true;
            p_analysis.emplace(p_folder.get("main.shade"), options);
        }

        [[nodiscard]] shade::program_analysis &get_analysis() {
            return *p_analysis;
        }

        [[nodiscard]] shade::editor_cursor get_cursor() const {
            return {.path = p_folder.get(p_marked_file), .text = *p_text, .position = p_position};
        }

        [[nodiscard]] std::filesystem::path get_path(const std::string_view name) const {
            return p_folder.get(name);
        }

        static std::string describe(const shade::editor_range &range) {
            return std::format("{}:{}-{}:{}", range.start.line, range.start.character, range.end.line, range.end.character);
        }

        static std::string describe(const shade::file_range &place) {
            return std::format("{} {}", place.path.filename().string(), describe(place.range));
        }
};

#endif //SHADE_TESTS_MARKED_PROGRAM_HPP
