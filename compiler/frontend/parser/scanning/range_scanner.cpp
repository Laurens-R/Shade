//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "range_scanner.hpp"

#include <cstddef>
#include <format>
#include <string_view>
#include <utility>

#include <shared/spelling.hpp>

#include "parse_methods.hpp"
#include "range_keys.hpp"
#include "range_parser.hpp"

namespace shade {
    /// Maps the construct that starts at current_token_index, and moves the index past it. Returns false if no rule matches.
    using construct_mapper = bool (*)(const std::vector<language_token> &tokens, size_t &current_token_index, size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context);

    /// Maps all constructs in a range of tokens.
    static void map_scope(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context, const construct_mapper map_construct) {
        size_t current_token_index = from_token_index;

        //for an empty body, from_token_index is larger than to_token_index.
        while (current_token_index <= to_token_index) {
            if (!map_construct(tokens, current_token_index, to_token_index, results, context)) {
                //the statement rule did not match either, so there is no `;` in the rest of this scope to continue after.
                const auto &token = tokens[current_token_index];
                context.log_error(token.position, cstring(std::format("Expected a declaration or statement. Check for a missing '{}' or bracket.", spelling::actions::end_of_statement)));
                return;
            }

            //a `;` after a closing brace does nothing.
            if (current_token_index <= to_token_index
                && tokens[current_token_index].has_spelling(spelling::actions::end_of_statement)
                && tokens[current_token_index - 1].has_spelling(spelling::scopes::end_body)) {
                current_token_index++;
            }
        }
    }

    /// Tries a single rule. If it has a body with constructs in it, these become the children of the result.
    static bool map_rule(const range_parser &rule, const std::string_view required_key, const construct_mapper map_body_construct, const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        auto result = rule.try_capture(tokens, current_token_index, to_token_index);

        //a rule also matches if the tokens run out before its last part.
        const auto required_range = result.get_captured_range(required_key);

        if (!result.matched || !required_range) {
            return false;
        }

        if (map_body_construct != nullptr) {
            map_scope(tokens, required_range->from_token_index + 1, required_range->to_token_index - 1, result.child_results, context, map_body_construct);
        }

        current_token_index = result.range_to_index;
        results.push_back(std::move(result));

        return true;
    }

    /// Creates the function that tries a single rule at the current token. It may only be used while the given arguments exist.
    static auto create_rule_mapper(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        return [&tokens, &current_token_index, to_token_index, &results, &context](const range_parser &rule, const std::string_view required_key, const construct_mapper map_body_construct) {
            return map_rule(rule, required_key, map_body_construct, tokens, current_token_index, to_token_index, results, context);
        };
    }

    /// Maps the constructs that are allowed in every body.
    static bool map_statement(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = create_rule_mapper(tokens, current_token_index, to_token_index, results, context);

        if (try_rule(parsers.if_conditional, range_keys::if_body, map_statement)) {
            //else-if and else are only tried here, because they can only be used after an if.
            while (try_rule(parsers.if_else_conditional, range_keys::if_else_body, map_statement)) {
            }

            try_rule(parsers.else_conditional, range_keys::else_body, map_statement);
            return true;
        }

        if (try_rule(parsers.for_loop, range_keys::for_loop_body, map_statement)
            || try_rule(parsers.foreach_loop, range_keys::foreach_loop_body, map_statement)
            || try_rule(parsers.while_loop, range_keys::while_loop_body, map_statement)
            || try_rule(parsers.raw_scope, range_keys::raw_scope, map_statement)) {
            return true;
        }

        if (!try_rule(parsers.statements, range_keys::statement_expression, nullptr)) {
            return false;
        }

        //the statement rule does not consume the `;`.
        current_token_index++;

        return true;
    }

    /// Maps a member of a struct.
    static bool map_struct_member(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = create_rule_mapper(tokens, current_token_index, to_token_index, results, context);

        return try_rule(parsers.attributes, range_keys::attribute_name, nullptr)
               || try_rule(parsers.constructors, range_keys::constructor_body, map_statement)
               || try_rule(parsers.destructors, range_keys::destructor_body, map_statement)
               || try_rule(parsers.functions, range_keys::function_body, map_statement)
               || map_statement(tokens, current_token_index, to_token_index, results, context);
    }

    /// Maps a member of a module or of the global module.
    static bool map_module_member(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = create_rule_mapper(tokens, current_token_index, to_token_index, results, context);

        return try_rule(parsers.attributes, range_keys::attribute_name, nullptr)
               || try_rule(parsers.modules, range_keys::module_body, map_module_member)
               || try_rule(parsers.structs, range_keys::struct_body, map_struct_member)
               || try_rule(parsers.enums, range_keys::enum_body, nullptr)
               || try_rule(parsers.functions, range_keys::function_body, map_statement)
               || try_rule(parsers.external_functions, range_keys::external_function_end, nullptr)
               || map_statement(tokens, current_token_index, to_token_index, results, context);
    }

    std::vector<parsed_ranges> range_scanner::scan(const std::vector<language_token> &tokens, compile_context &context) {
        std::vector<parsed_ranges> code_map;

        if (!tokens.empty()) {
            map_scope(tokens, 0, tokens.size() - 1, code_map, context, map_module_member);
        }

        return code_map;
    }

    std::vector<parsed_ranges> range_scanner::scan_body(const std::vector<language_token> &tokens, const size_t begin_token_index, const size_t end_token_index, compile_context &context) {
        std::vector<parsed_ranges> code_map;
        map_scope(tokens, begin_token_index + 1, end_token_index - 1, code_map, context, map_statement);

        return code_map;
    }
} // shade
