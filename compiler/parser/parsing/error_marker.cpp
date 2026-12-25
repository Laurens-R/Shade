//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include "error_marker.hpp"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <variant>

#include "../../meta/function_definition.hpp"
#include "../../meta/generated_origin.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"

namespace shade {
    static source_position get_position(const language_token &token) {
        return {token.line, token.column};
    }

    /// Whether a position is in a range of tokens, or between two of them. The lexer can report something that has no token.
    static bool contains_position(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index, const source_position &position) {
        return get_position(tokens[from_token_index]) <= position && position <= get_position(tokens[to_token_index]);
    }

    static size_t get_first_token_index(const variable_definition &variable) {
        return variable.attributes.empty() ? variable.type_declaration.token_index_from : variable.attributes.front().token_index;
    }

    static size_t get_first_token_index(const function_argument &argument) {
        return argument.type.token_index_from;
    }

    static void mark_declarations(auto &declarations, const std::vector<language_token> &tokens, const source_position &position) {
        for (auto &declaration : declarations) {
            //the token after the declaration is included, because an empty one is reported there
            if (contains_position(tokens, get_first_token_index(declaration), declaration.declaration_end_token_index, position)) {
                declaration.has_errors = true;
            }
        }
    }

    static void mark_definition(module_definition &module, const std::vector<language_token> &tokens, const source_position &position) {
        module.has_errors = true;
        mark_declarations(module.variables, tokens, position);
    }

    static void mark_definition(type_definition &type, const std::vector<language_token> &tokens, const source_position &position) {
        type.has_errors = true;
        mark_declarations(type.fields, tokens, position);
    }

    static void mark_definition(function_definition &function, const std::vector<language_token> &tokens, const source_position &position) {
        function.has_errors = true;
        mark_declarations(function.arguments, tokens, position);
        mark_declarations(function.variables, tokens, position);
    }

    static void take_over_marks(auto &declarations, const auto &template_declarations) {
        for (auto &&[declaration, template_declaration] : std::views::zip(declarations, template_declarations)) {
            declaration.has_errors = declaration.has_errors || template_declaration.has_errors;
        }
    }

    /// Whether the code that a definition was generated for has an error.
    static bool has_marked_surroundings(const generated_origin &origin, const module_definition &module) {
        if (origin.external_function != nullptr) {
            return origin.external_function->has_errors;
        }

        return origin.surrounding_function != nullptr ? origin.surrounding_function->has_errors : module.has_errors;
    }

    void error_marker::mark(const definition_pointer &definition, const source_position &position, const std::vector<language_token> &tokens) {
        std::visit([&tokens, &position](auto *const marked_definition) { mark_definition(*marked_definition, tokens, position); }, definition);
    }

    void error_marker::mark_all(const std::vector<located_definition> &definitions, const std::vector<language_token> &tokens, compile_context &context) {
        auto &program_structure = context.get_program_structure();

        for (const auto &error : context.get_errors()) {
            const source_position position = {error.line, error.column};

            //the last definition around the position is the innermost one
            const auto inside_to_outside = std::views::reverse(definitions);
            const auto innermost = std::ranges::find_if(inside_to_outside, [&tokens, &position](const located_definition &definition) {
                return contains_position(tokens, definition.from_token_index, definition.ranges->range_to_index - 1, position);
            });

            mark(innermost != inside_to_outside.end() ? innermost->definition : program_structure.get_global_module(), position, tokens);

            if (error.origin) {
                mark(error.origin->instance, error.origin->position, tokens);
            }
        }

        //an instance is always added after its template, which can be an instance itself
        for (auto *const type : program_structure.get_types()) {
            if (type->generic_type != nullptr) {
                type->has_errors = type->has_errors || type->generic_type->has_errors;
                take_over_marks(type->fields, type->generic_type->fields);
            }
        }

        for (auto *const function : program_structure.get_functions()) {
            if (function->generic_function != nullptr) {
                function->has_errors = function->has_errors || function->generic_function->has_errors;
                take_over_marks(function->arguments, function->generic_function->arguments);
            }

            //a surrounding function is always added before the definitions that are generated for it
            if (const auto &origin = function->get_generated_origin()) {
                function->has_errors = function->has_errors || has_marked_surroundings(*origin, *function->related_module);
            }
        }

        for (auto *const type : program_structure.get_types()) {
            if (type->generated_from) {
                type->has_errors = type->has_errors || has_marked_surroundings(*type->generated_from, *type->related_module);
            }
        }
    }
} // shade
