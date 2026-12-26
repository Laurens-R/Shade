//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "token_utils.hpp"

#include <string_view>

#include "../../lang/ops_and_actions.hpp"
#include "../../lang/path_utils.hpp"
#include "../../lang/spelling.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/range_keys.hpp"

namespace shade {
    static bool is_opening_bracket(const language_token &token) {
        return token.has_spelling(spelling::groups::begin_group)
               || token.has_spelling(spelling::scopes::begin_body)
               || token.has_spelling(spelling::types::array_index_begin);
    }

    static bool is_closing_bracket(const language_token &token) {
        return token.has_spelling(spelling::groups::end_group)
               || token.has_spelling(spelling::scopes::end_body)
               || token.has_spelling(spelling::types::array_index_end);
    }

    /// The positions of the tokens for which the condition is true. The ones between nested brackets are skipped.
    static std::vector<size_t> find_tokens(const std::vector<language_token> &tokens, const token_part part, const bracket_kinds kinds, const auto &condition) {
        std::vector<size_t> positions;
        size_t open_bracket_count = 0;
        size_t open_generic_count = 0;

        for (size_t token_index = part.from_token_index; token_index < part.end_token_index; ++token_index) {
            const auto &token = tokens[token_index];

            if (open_bracket_count == 0 && open_generic_count == 0 && condition(token)) {
                positions.push_back(token_index);
            } else if (is_opening_bracket(token)) {
                open_bracket_count++;
            } else if (open_bracket_count > 0 && is_closing_bracket(token)) {
                open_bracket_count--;
            } else if (kinds == bracket_kinds::including_generics && open_bracket_count == 0) {
                //between other brackets, such as in the size of an array, `<` can be a comparison or a shift
                if (token.has_spelling(spelling::generics::generic_begin)) {
                    open_generic_count++;
                } else if (open_generic_count > 0 && token.has_spelling(spelling::generics::generic_end)) {
                    open_generic_count--;
                }
            }
        }

        return positions;
    }

    std::vector<size_t> token_utils::find_outside_brackets(const std::vector<language_token> &tokens, const token_part part, const std::string_view spelling, const bracket_kinds kinds) {
        return find_tokens(tokens, part, kinds, [&spelling](const language_token &token) { return token.has_spelling(spelling); });
    }

    std::vector<size_t> token_utils::find_assignments(const std::vector<language_token> &tokens, const token_part part, const bracket_kinds kinds) {
        return find_tokens(tokens, part, kinds, [](const language_token &token) {
            //this is asked for every token, and nearly all of them can be excluded without looking up the operation
            const bool can_be_assignment = token.kind == token_kind::symbol && (token.text.to_std_string_view().ends_with(spelling::variables::assignment) || token.has_spelling(spelling::variables::move_assignment));

            return can_be_assignment && is_assignment_operation(get_operation_from_token(token));
        });
    }

    std::vector<token_part> token_utils::split_outside_brackets(const std::vector<language_token> &tokens, const token_part part, const std::string_view separator, const bracket_kinds kinds) {
        return split_at(part, find_outside_brackets(tokens, part, separator, kinds));
    }

    size_t token_utils::count_generics(const std::vector<language_token> &tokens, const std::optional<parsed_range> &list) {
        if (!list || list->from_token_index + 1 == list->to_token_index) {
            return 0;
        }

        return split_outside_brackets(tokens, {list->from_token_index + 1, list->to_token_index}, spelling::functions::func_argument_separator, bracket_kinds::including_generics).size();
    }

    std::vector<token_part> token_utils::split_at(const token_part part, const std::vector<size_t> &separator_indexes) {
        std::vector<token_part> parts;
        size_t from_token_index = part.from_token_index;

        for (const size_t separator_index : separator_indexes) {
            parts.push_back({from_token_index, separator_index});
            from_token_index = separator_index + 1;
        }

        parts.push_back({from_token_index, part.end_token_index});

        return parts;
    }

    bool token_utils::is_identifier(const language_token &token) {
        return token.is_identifier;
    }

    bool token_utils::is_primitive_literal(const language_token &token) {
        //most tokens are an identifier or symbol, and those are never a literal
        return token.kind != token_kind::symbol && !token.is_identifier && symbol_utils::is_primitive_literal(token.text);
    }

    bool token_utils::are_adjacent_symbols(const language_token &first, const language_token &second) {
        return first.kind == token_kind::symbol
               && second.kind == token_kind::symbol
               && first.position.part == second.position.part
               && first.position.line == second.position.line
               && first.position.column + first.text.length() == second.position.column;
    }

    path_in_source token_utils::read_path(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index) {
        const auto path_result = parse_methods::get_instance().paths.try_capture(tokens, from_token_index, last_token_index);
        const auto path_range = path_result.get_captured_range(range_keys::path);

        if (!path_range) {
            return {tokens[from_token_index].text, from_token_index};
        }

        const size_t to_token_index = path_range.value().to_token_index;

        return {path_utils::get_path_from_tokens(tokens, from_token_index, to_token_index), to_token_index};
    }
} // shade
