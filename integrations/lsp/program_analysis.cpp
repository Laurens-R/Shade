//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "program_analysis.hpp"

#include <algorithm>

namespace shade {
    program_analysis::program_analysis(const std::filesystem::path &main_file, const compile_options &options) : p_sources(options) {
        //there is no bytecode, so there is no result either
        static_cast<void>(p_compiler.compile_from_path(source_finder::get_text(main_file), options));
    }

    const source_text *program_analysis::get_text(const std::filesystem::path &real_path) {
        auto text = p_texts.find(real_path.native());

        if (text == p_texts.end()) {
            const auto source = p_sources.read(real_path);
            text = p_texts.emplace(real_path.native(), source ? std::optional<source_text>(*source) : std::nullopt).first;
        }

        return text->second ? &*text->second : nullptr;
    }

    const std::vector<diagnostic> &program_analysis::get_errors() const {
        return p_compiler.get_errors();
    }

    const std::vector<diagnostic> &program_analysis::get_warnings() const {
        return p_compiler.get_warnings();
    }

    program_structure &program_analysis::get_program_structure() {
        return p_compiler.get_program_structure();
    }

    bool program_analysis::has_definitions() {
        auto &structure = get_program_structure();
        const bool has_type = std::ranges::any_of(structure.get_types(), [](const type_definition *type) { return !type->is_primitive; });

        return has_type || !structure.get_functions().empty() || !structure.get_modules().empty() || !structure.get_global_module()->variables.empty();
    }

    bool program_analysis::contains(const std::filesystem::path &real_path) const {
        return find_position(real_path, {.line = 1, .column = 1}).has_value();
    }

    std::optional<source_position> program_analysis::find_position(const std::filesystem::path &real_path, const source_position &place) const {
        return p_compiler.get_source_table().find_position(real_path, place.line, place.column);
    }

    const std::filesystem::path &program_analysis::get_path(const source_position &position) const {
        return p_compiler.get_source_table().get_path(position);
    }

    file_range program_analysis::get_token_place(const source_position &position) {
        const auto &path = get_path(position);
        const auto *const text = get_text(path);
        //also for an error without a place, and for a main file that cannot be read
        constexpr editor_range first_character = {.start = {}, .end = {.line = 0, .character = 1}};

        return {.path = path, .range = text == nullptr || position.line == 0 ? first_character : text->get_token_range(position)};
    }

    file_range program_analysis::get_place(const source_range &range) {
        auto place = get_token_place(range.start);

        if (get_path(range.end) == place.path) {
            place.range.end = get_token_place(range.end).range.end;
        } else if (const auto *const text = get_text(place.path)) {
            place.range.end = text->get_end();
        }

        return place;
    }
} // shade
