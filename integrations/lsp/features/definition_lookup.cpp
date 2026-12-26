//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "definition_lookup.hpp"

#include "../name_reader.hpp"

namespace shade {
    std::vector<found_definition> definition_lookup::find(program_analysis &analysis, const editor_cursor &cursor) {
        const auto tokens = cursor.text.read_name(cursor.position);

        if (tokens.empty()) {
            return {};
        }

        const auto parts = name_reader::read(tokens, tokens.size() - 1);
        //the start of the name, so that a variable is also found at its own declaration
        const auto position = analysis.find_position(cursor.path, tokens.back().position);

        if (!parts || !position) {
            return {};
        }

        const definition_finder finder(analysis.get_program_structure());

        return finder.find(*parts, finder.find_place(*position));
    }

    std::vector<file_range> definition_lookup::find_places(program_analysis &analysis, const editor_cursor &cursor) {
        std::vector<file_range> places;

        for (const auto &definition : find(analysis, cursor)) {
            for (const auto &position : definition_finder::get_positions(definition)) {
                places.push_back(analysis.get_token_place(position));
            }
        }

        return places;
    }
} // shade
