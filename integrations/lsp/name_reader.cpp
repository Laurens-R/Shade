//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "name_reader.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include <compiler/frontend/lang/spelling.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>

namespace shade {
    namespace {
        /// The `<` that belongs to a `>`, if everything between them can be a list of types.
        std::optional<size_t> find_start_of_generics(const std::vector<language_token> &tokens, const size_t closing_token_index) {
            size_t level = 0;

            for (size_t index = closing_token_index + 1; index-- > 0;) {
                const auto &token = tokens[index];

                if (token.has_spelling(spelling::generics::generic_end)) {
                    ++level;
                } else if (token.has_spelling(spelling::generics::generic_begin)) {
                    if (--level == 0) {
                        return index;
                    }
                } else {
                    const bool is_symbol_of_type = std::ranges::any_of(std::to_array<std::string_view>({
                        spelling::modules::module_separator,
                        spelling::functions::func_argument_separator,
                        spelling::types::array_index_begin,
                        spelling::types::array_index_end,
                        spelling::types::dynamic_array
                    }), [&token](const std::string_view symbol) { return token.has_spelling(symbol); });

                    if (token.kind != token_kind::name && token.kind != token_kind::number && !is_symbol_of_type) {
                        return std::nullopt;
                    }
                }
            }

            return std::nullopt;
        }
    }

    bool name_reader::is_opening_bracket(const language_token &token) {
        return token.has_spelling(spelling::groups::begin_group) || token.has_spelling(spelling::types::array_index_begin) || token.has_spelling(spelling::scopes::begin_body);
    }

    bool name_reader::is_closing_bracket(const language_token &token) {
        return token.has_spelling(spelling::groups::end_group) || token.has_spelling(spelling::types::array_index_end) || token.has_spelling(spelling::scopes::end_body);
    }

    std::optional<size_t> name_reader::find_opening_bracket(const std::vector<language_token> &tokens, const size_t closing_token_index) {
        size_t level = 0;

        for (size_t index = closing_token_index + 1; index-- > 0;) {
            if (is_closing_bracket(tokens[index])) {
                ++level;
            } else if (is_opening_bracket(tokens[index]) && --level == 0) {
                return index;
            }
        }

        return std::nullopt;
    }

    std::optional<std::vector<name_part>> name_reader::read(const std::vector<language_token> &tokens, const size_t last_token_index) {
        std::vector<name_part> parts;
        //the first token that has been read
        size_t start = last_token_index + 1;

        while (start > 0) {
            const auto &token = tokens[start - 1];
            const bool is_call = token.has_spelling(spelling::groups::end_group);

            if (is_call || token.has_spelling(spelling::types::array_index_end)) {
                const auto opening_bracket = find_opening_bracket(tokens, start - 1);

                if (!opening_bracket) {
                    return std::nullopt;
                }

                parts.push_back({.kind = is_call ? name_part_kind::call : name_part_kind::index});
                start = *opening_bracket;

                if (is_call && start > 0 && tokens[start - 1].has_spelling(spelling::generics::generic_end)) {
                    const auto generics = find_start_of_generics(tokens, start - 1);

                    if (!generics) {
                        return std::nullopt;
                    }

                    start = *generics;
                }

                continue;
            }

            if (!token.is_identifier && !token.has_spelling(spelling::structs::keyword_this)) {
                return std::nullopt;
            }

            cstring path = token.text;
            --start;

            while (start > 0 && tokens[start - 1].has_spelling(spelling::modules::module_separator)) {
                path = cstring(spelling::modules::module_separator) + path;
                --start;

                //otherwise, the path starts at the global module
                if (start == 0 || !tokens[start - 1].is_identifier) {
                    break;
                }

                path = tokens[start - 1].text + path;
                --start;
            }

            if (start == 0 || !tokens[start - 1].has_spelling(spelling::structs::member_access)) {
                parts.push_back({.kind = name_part_kind::name, .text = path});
                std::ranges::reverse(parts);

                return parts;
            }

            parts.push_back({.kind = name_part_kind::member, .text = path});
            --start;
        }

        return std::nullopt;
    }
} // shade
