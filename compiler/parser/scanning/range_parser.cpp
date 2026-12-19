//
// Created by laure on 10/09/2026.
//

#include "range_parser.hpp"
#include "parsedranges.hpp"

#include <algorithm>
#include <optional>
#include <ranges>

namespace shade {
    /// The token that closes the range that is opened at @p opening_token_index. Nested pairs are skipped, and so are the
    /// ranges between the two @p skipped_range_tokens, if there are any.
    static std::optional<size_t> find_closing_token(const std::vector<language_token> &tokens, const size_t opening_token_index, const size_t to_index, const cstring &from_token, const cstring &to_token, const std::vector<cstring> &skipped_range_tokens = {}) {
        size_t open_count = 0;

        for (size_t token_index = opening_token_index; token_index <= to_index; ++token_index) {
            if (tokens[token_index].has_spelling(from_token)) {
                open_count++;
            } else if (tokens[token_index].has_spelling(to_token) && --open_count == 0) {
                return token_index;
            } else if (!skipped_range_tokens.empty() && tokens[token_index].has_spelling(skipped_range_tokens.front())) {
                const auto skipped_to_index = find_closing_token(tokens, token_index, to_index, skipped_range_tokens.front(), skipped_range_tokens.back());
                if (!skipped_to_index) return std::nullopt;
                token_index = *skipped_to_index;
            }
        }

        return std::nullopt;
    }

    range_parser &range_parser::optional_match_and_capture_token(const cstring &token, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::optional_match_single,
            .match_tokens = {token},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::optional_match_and_capture_any_token(const std::vector<cstring> &tokens, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::optional_match_single,
            .match_tokens = tokens,
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::match_and_capture_token(const cstring &token, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::match_single,
            .match_tokens = {token},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::match_and_capture_any_token(const std::vector<cstring> &tokens, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::match_any,
            .match_tokens = tokens,
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::capture_tokens_by_count(size_t count, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::take_n,
            .match_tokens = {},
            .skip_count = count,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::capture_joined_tokens(const cstring &separator, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::take_joined,
            .match_tokens = {separator},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::if_next_token_present(const cstring &token) {
        _parse_instructions.push_back({
            .type = instruction_type::if_next_token_present,
            .match_tokens = {token},
            .skip_count = 0,
            .key = cstring::empty(),
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::skip_tokens_by(size_t count) {
        _parse_instructions.push_back({
            .type = instruction_type::skip_count,
            .match_tokens = {},
            .skip_count = count,
            .key = cstring::empty(),
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::skip_token_until(const cstring &token) {
        _parse_instructions.push_back({
            .type = instruction_type::skip_until,
            .match_tokens = {token},
            .skip_count = 0,
            .key = cstring::empty(),
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::take_token_until(const cstring &token, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::take_until,
            .match_tokens = {token},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::take_token_until_outside_range(const cstring &token, const cstring &from, const cstring &to, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::take_until,
            .match_tokens = {token},
            .nested_range_tokens = {from, to},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::optional_capture_range(const cstring &from, const cstring &to, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::optional_match_range,
            .match_tokens = {from, to},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::optional_capture_range_outside_range(const cstring &from, const cstring &to, const cstring &skipped_from, const cstring &skipped_to, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::optional_match_range,
            .match_tokens = {from, to},
            .nested_range_tokens = {skipped_from, skipped_to},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::capture_range(const cstring &from, const cstring &to, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::match_range,
            .match_tokens = {from, to},
            .skip_count = 0,
            .key = key,
            .previous_key = cstring::empty()
        });
        return *this;
    }

    range_parser &range_parser::optional_take_until_if_previous_key(const cstring &previous_key, const std::vector<cstring> &until_tokens, const cstring &key) {
        _parse_instructions.push_back({
            .type = instruction_type::optional_take_until_if_previous_key,
            .match_tokens = until_tokens,
            .skip_count = 0,
            .key = key,
            .previous_key = previous_key
        });

        return *this;
    }

    range_parser &range_parser::set_type(const cstring &type_key) {
        capture_type_key = type_key;
        return *this;
    }

    parsed_ranges range_parser::try_capture(const std::vector<language_token> &tokens, size_t from_index, size_t to_index) const {
        parsed_ranges results;
        results.type_key = capture_type_key;

        if (from_index > to_index) {
            results.failure_message = "Invalid range: from_index must be less than to_index";
            results.matched         = false;
            return results;
        }

        if (from_index >= tokens.size() || to_index >= tokens.size()) {
            results.failure_message = "Invalid range: from_index or to_index is out of bounds";
            results.matched         = false;
            return results;
        }

        results.range_from_index   = from_index;
        size_t current_token_index = from_index;

        auto contains_token = [](const language_token &token, const std::vector<cstring> &tokens_to_check) -> bool {
            return std::ranges::any_of(tokens_to_check, [&](const cstring &spelling) { return token.has_spelling(spelling); });
        };

        for (auto &instruction: _parse_instructions) {
            bool matched = false;

            if (current_token_index > to_index) {
                results.failure_message = "Range not found within tokens.";
                matched                 = false;
                break;
            }

            bool stop_iterating = false;

            switch (instruction.type) {
                case instruction_type::optional_match_single: {
                    if (!contains_token(tokens[current_token_index], instruction.match_tokens)) {
                        continue;
                    }
                }
                //we fall through on purpose: the token is captured below.
                case instruction_type::match_single: {
                    if (contains_token(tokens[current_token_index], instruction.match_tokens)) {
                        results.add_captured_range(current_token_index, current_token_index, instruction.key);
                        matched = true;
                    } else {
                        results.failure_message = "Failed to match single token.";
                        matched                 = false;
                        break;
                    }
                    current_token_index++;

                }
                break;
                case instruction_type::match_any: {
                    if (contains_token(tokens[current_token_index], instruction.match_tokens)) {
                        results.add_captured_range(current_token_index, current_token_index, instruction.key);
                        matched = true;
                    } else {
                        results.failure_message = "Failed to match any of the specified tokens.";
                        matched                 = false;
                        break;
                    }
                    current_token_index++;

                }
                break;
                case instruction_type::optional_match_range: {
                    if (!(instruction.match_tokens.size() == 2)) {
                        results.failure_message = "Invalid range capture instruction.";
                        matched                 = false;
                        break;
                    }

                    auto from_token = instruction.match_tokens.at(0);
                    auto to_token   = instruction.match_tokens.at(1);

                    if (!tokens[current_token_index].has_spelling(from_token)) {
                        continue;
                    }
                }
                //we faill through on purpose so we don't have to duplicate
                //the range logic.
                case instruction_type::match_range: {
                    if (!(instruction.match_tokens.size() == 2)) {
                        results.failure_message = "Invalid range capture instruction.";
                        matched                 = false;
                        break;
                    }

                    auto from_token = instruction.match_tokens.at(0);
                    auto to_token   = instruction.match_tokens.at(1);

                    if (!tokens[current_token_index].has_spelling(from_token)) {
                        results.failure_message = "Did not find expected opening token at start of range.";
                        matched                 = false;
                        break;
                    }

                    const auto closing_token_index = find_closing_token(tokens, current_token_index, to_index, from_token, to_token, instruction.nested_range_tokens);
                    if (!closing_token_index) {
                        if (instruction.type == instruction_type::optional_match_range) {
                            continue;
                        }

                        results.failure_message = "The range is never closed.";
                        matched                 = false;
                        break;
                    }

                    results.add_captured_range(current_token_index, *closing_token_index, instruction.key);
                    current_token_index = *closing_token_index + 1;
                    matched = true;
                }
                break;
                case instruction_type::take_n: {
                    //we are doing a +1 correction because we are including the token at the current index
                    if (instruction.skip_count > to_index - current_token_index + 1) {
                        results.failure_message = "Skipped beyond token range.";
                        matched                 = false;
                        break;
                    }

                    size_t start_index = current_token_index;
                    results.add_captured_range(start_index, start_index + instruction.skip_count - 1, instruction.key);

                    current_token_index += instruction.skip_count;


                    matched = true;
                }
                break;
                case instruction_type::take_joined: {
                    const auto &separator = instruction.match_tokens.front();
                    const size_t start_index = current_token_index;
                    const auto is_separator_at = [&](const size_t index) {
                        return index <= to_index && index < tokens.size() && tokens[index].has_spelling(separator);
                    };

                    if (is_separator_at(current_token_index)) {
                        current_token_index++;
                    }

                    //each step moves past one separator, onto the token after it
                    while (is_separator_at(current_token_index + 1)) {
                        current_token_index += 2;
                    }

                    if (current_token_index > to_index || current_token_index >= tokens.size()) {
                        results.failure_message = "Expected a token after the separator.";
                        matched                 = false;
                        break;
                    }

                    results.add_captured_range(start_index, current_token_index, instruction.key);
                    current_token_index++;
                    matched = true;
                }
                break;
                case instruction_type::if_next_token_present: {
                    if (contains_token(tokens[current_token_index], instruction.match_tokens)) {

                        if (current_token_index > to_index) {
                            results.failure_message = "Range not found within tokens.";
                            matched                 = false;
                            break;
                        }

                        matched = true;
                    } else {
                        stop_iterating = true;
                        matched        = true;
                        break;
                    }
                }
                break;
                case instruction_type::skip_count: {
                    //we are doing a +1 correction because we are including the token at the current index
                    if (instruction.skip_count > to_index - current_token_index + 1) {
                        results.failure_message = "Skipped beyond token range.";
                        matched                 = false;
                        break;
                    }
                    current_token_index += instruction.skip_count;
                    matched             = true;
                }
                break;
                case instruction_type::optional_take_until_if_previous_key: {
                    auto result_size = results.get_size();
                    if (result_size == 0) {
                        continue;
                    }

                    auto previous = results.get_captured_range_at(result_size - 1);
                    if (!previous) {
                        continue;
                    }

                    auto previous_value = previous.value();

                    if (previous_value.key != instruction.previous_key) {
                        continue;
                    }
                }
                //we purposefully fall through here to leverage the existing skip unit logic
                case instruction_type::take_until:
                case instruction_type::skip_until: {
                    if (instruction.match_tokens.empty()) {
                        results.failure_message = "No tokens to skip until.";
                        matched                 = false;
                        break;
                    }

                    auto start_token_index = current_token_index;

                    bool found = false;
                    while (current_token_index <= to_index) {

                        if (contains_token(tokens[current_token_index], instruction.match_tokens)) {
                            found = true;
                            break;
                        }

                        //a token inside a nested range does not count.
                        if (!instruction.nested_range_tokens.empty()) {
                            const auto &from_token = instruction.nested_range_tokens.front();
                            const auto &to_token   = instruction.nested_range_tokens.back();

                            //this closes a range that contains the current one.
                            if (tokens[current_token_index].has_spelling(to_token)) break;

                            if (tokens[current_token_index].has_spelling(from_token)) {
                                const auto closing_token_index = find_closing_token(tokens, current_token_index, to_index, from_token, to_token);
                                if (!closing_token_index) break;
                                current_token_index = *closing_token_index;
                            }
                        }

                        current_token_index++;
                    }

                    if (!found) {
                        results.failure_message = "Range not found within tokens.";
                        matched                 = false;
                        break;
                    } else {
                        matched = true;

                        if (instruction.type == instruction_type::optional_take_until_if_previous_key
                            || instruction.type == instruction_type::take_until) {
                            results.add_captured_range(start_token_index, current_token_index, instruction.key);
                        }
                    }
                }
                break;
                case instruction_type::undefined:
                default:
                    break;
            }

            if (!matched) {
                results.reset();
                results.matched = false;
                break;
            }

            if (stop_iterating) {
                break;
            }
        }

        results.range_to_index = current_token_index;

        return results;
    }


}
