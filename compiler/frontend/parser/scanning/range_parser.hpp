//
// Created by laure on 10/09/2026.
//

#ifndef SHADE_RANGE_CAPTURE_H
#define SHADE_RANGE_CAPTURE_H

#include <cstddef>
#include <string_view>
#include <vector>

#include "../../../../shared/utils/cstring.hpp"
#include "../../lexer/language_token.hpp"

#include "parsed_ranges.hpp"

namespace shade {
    /// A parser utility that captures ranges of tokens based on instructions and which can
    /// store parsed ranges under a key. This helps in saving a lot of manual token loops.
    class range_parser {
        private:
            enum class instruction_type {
                match_any,
                match_single,
                match_range,
                take_count,
                take_joined,
                take_until,
                skip_until,
                skip_count,
                if_next_token_present,
                optional_match_single,
                optional_match_range,
                optional_match_repeated,
                optional_take_until_if_previous_key,
                undefined
            };

            struct parse_instruction {
                instruction_type type = instruction_type::undefined;
                std::vector<cstring> match_tokens = {};
                /// The opening and closing token of the ranges that are skipped while searching. Empty if nothing is skipped.
                std::vector<cstring> nested_range_tokens = {};
                size_t skip_count = 0;
                std::string_view key = {};
                std::string_view previous_key = {};
            };

            std::string_view p_capture_type_key;
            std::vector<parse_instruction> p_parse_instructions;

            range_parser &add_instruction(const parse_instruction &instruction);

        public:
            /// Check if an optional token is present and capture it under the given key. Otherwise proceed to the next token.
            range_parser &optional_match_and_capture_token(const cstring &token, std::string_view key);

            /// Capture the token as often as it is repeated, as one range under the given key. Otherwise proceed to the next token.
            range_parser &optional_capture_repeated_token(const cstring &token, std::string_view key);

            /// Check if any of the given tokens is present and capture it under the given key. Otherwise proceed to the next token.
            range_parser &optional_match_and_capture_any_token(const std::vector<cstring> &tokens, std::string_view key);

            /// Check if a token is present and capture it under the given key. The try_capture method will return early if it fails and its result will have the matched field set to false.
            range_parser &match_and_capture_token(const cstring &token, std::string_view key);

            /// Check if any of the given tokens is present and capture it under the given key. The try_capture method will return early if it fails and its result will have the matched field set to false.
            range_parser &match_and_capture_any_token(const std::vector<cstring> &tokens, std::string_view key);

            /// Simply take the next tokens by count and capture them under the given key.
            range_parser &capture_tokens_by_count(size_t count, std::string_view key);

            /// Capture one token, and every next token that is joined to it by the separator, including the separators.
            /// A separator before the first token is captured as well.
            range_parser &capture_joined_tokens(const cstring &separator, std::string_view key);

            /// A conditional requirement that will return early if the next token is not present. If it is present, the rest of the instructions will execute.
            range_parser &if_next_token_present(const cstring &token);

            /// Skip the next tokens by count. These tokens will not be captured (aka ignored).
            range_parser &skip_tokens_by(size_t count);

            /// Skip the next tokens until the given token is found. These tokens will not be captured (aka ignored).
            range_parser &skip_token_until(const cstring &token);

            /// Take the next tokens until the given token is found. These tokens will be captured under the provided key.
            range_parser &take_token_until(const cstring &token, std::string_view key);

            /// Take the next tokens until the given token is found outside every nested range, such as the body of a lambda.
            range_parser &take_token_until_outside_range(const cstring &token, const cstring &from, const cstring &to, std::string_view key);

            /// Optionally capture the range, if it is present. Otherwise proceed to the next token.
            range_parser &optional_capture_range(const cstring &from, const cstring &to, std::string_view key);

            /// Optionally capture the range, without looking for the end in the skipped ranges. A `>` in the size of an array does not end generic arguments, for example.
            range_parser &optional_capture_range_outside_range(const cstring &from, const cstring &to, const cstring &skipped_from, const cstring &skipped_to, std::string_view key);

            /// Capture the range. These tokens will be captured under the provided key. The try_capture method will return early if it fails and its result will have the matched field set to false.
            range_parser &capture_range(const cstring &from, const cstring &to, std::string_view key);

            /// Optionally take the next tokens until any of the given tokens is found IF the previous range key is present. These tokens will be captured under the provided key.
            range_parser &optional_take_until_if_previous_key(std::string_view previous_key, const std::vector<cstring> &until_tokens, std::string_view key);

            /// This allows to set a type identifier for the captured/parsed range.
            range_parser &set_type(std::string_view type_key);

            /// Executes the parser using the provided rules.
            [[nodiscard]] parsed_ranges try_capture(const std::vector<language_token> &tokens, size_t from_index, size_t to_index) const;
    };
} // shade

#endif //SHADE_RANGE_CAPTURE_H
