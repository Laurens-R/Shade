//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_ERROR_MARKER_HPP
#define SHADE_ERROR_MARKER_HPP

#include <cstddef>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/definition_pointer.hpp"
#include "../../meta/source_position.hpp"
#include "../scanning/parsed_ranges.hpp"

namespace shade {
    /// Sets `has_errors` of the definitions that have an error, so that a later step can skip them.
    class error_marker {
        public:
            /// A definition, or one part of a module, with its place in the source.
            struct located_definition {
                const parsed_ranges *ranges;
                definition_pointer definition;
                /// The first token of the declaration, including the attributes before it.
                size_t from_token_index;
            };

            /// Marks a definition, and the parameter, field or variable in it of which the declaration contains the position.
            static void mark(const definition_pointer &definition, const source_position &position, const std::vector<language_token> &tokens);

            /// Marks the definitions around all errors that have been logged, and the instances of these definitions. A definition must come after the one that contains it.
            static void mark_all(const std::vector<located_definition> &definitions, const std::vector<language_token> &tokens, compile_context &context);
    };
} // shade

#endif //SHADE_ERROR_MARKER_HPP
