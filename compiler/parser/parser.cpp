//
// Created by laure on 10/09/2026.
//

#include "parser.hpp"

#include "body_parser.hpp"
#include "functionparser.hpp"
#include "range_parser.hpp"
#include "../lang/spelling.hpp"
#include "parser_range_keys.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/function_definition.hpp"
#include "parse_methods.hpp"

//todo: refactor file

namespace shade {
    parser::parser(compile_context &context, const std::vector<language_token> &tokens)
        : _context(context), _tokens(tokens) {}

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
                context.log_error(token.line, token.column, "Expected a declaration or statement. Check for a missing ';' or bracket.");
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
    static bool map_rule(const range_parser &rule, const char *required_key, const construct_mapper map_body_construct, const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        auto result = rule.try_capture(tokens, current_token_index, to_token_index);

        //a rule also matches if the tokens run out before its last part.
        const auto required_range = result.get_captured_range(required_key);
        if (!result.matched || !required_range) return false;

        if (map_body_construct != nullptr) {
            map_scope(tokens, required_range->from_token_index + 1, required_range->to_token_index - 1, result.child_results, context, map_body_construct);
        }

        current_token_index = result.range_to_index;
        results.push_back(std::move(result));
        return true;
    }

    /// Maps the constructs that are allowed in every body.
    static bool map_statement(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = [&](const range_parser &rule, const char *body_key) {
            return map_rule(rule, body_key, map_statement, tokens, current_token_index, to_token_index, results, context);
        };

        if (try_rule(parsers.if_conditional, range_keys::if_body)) {
            //else-if and else are only tried here, because they can only be used after an if.
            while (try_rule(parsers.if_else_conditional, range_keys::if_else_body)) {}
            try_rule(parsers.else_conditional, range_keys::else_body);
            return true;
        }

        if (try_rule(parsers.for_loop, range_keys::for_loop_body)
            || try_rule(parsers.foreach_loop, range_keys::foreach_loop_body)
            || try_rule(parsers.while_loop, range_keys::while_loop_body)
            || try_rule(parsers.raw_scope, range_keys::raw_scope)) {
            return true;
        }

        if (!map_rule(parsers.statements, range_keys::statement_expression, nullptr, tokens, current_token_index, to_token_index, results, context)) {
            return false;
        }

        //the statement rule does not consume the `;`.
        current_token_index++;
        return true;
    }

    /// Maps a member of a struct.
    static bool map_struct_member(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = [&](const range_parser &rule, const char *required_key, const construct_mapper map_body_construct) {
            return map_rule(rule, required_key, map_body_construct, tokens, current_token_index, to_token_index, results, context);
        };

        return try_rule(parsers.attributes, range_keys::attribute_name, nullptr)
               || try_rule(parsers.constructors, range_keys::constructor_body, map_statement)
               || try_rule(parsers.destructors, range_keys::destructor_body, map_statement)
               || try_rule(parsers.functions, range_keys::function_body, map_statement)
               || map_statement(tokens, current_token_index, to_token_index, results, context);
    }

    /// Maps a member of a module or of the global module.
    static bool map_module_member(const std::vector<language_token> &tokens, size_t &current_token_index, const size_t to_token_index, std::vector<parsed_ranges> &results, compile_context &context) {
        const auto &parsers = parse_methods::get_instance();
        const auto try_rule = [&](const range_parser &rule, const char *required_key, const construct_mapper map_body_construct) {
            return map_rule(rule, required_key, map_body_construct, tokens, current_token_index, to_token_index, results, context);
        };

        return try_rule(parsers.attributes, range_keys::attribute_name, nullptr)
               || try_rule(parsers.modules, range_keys::module_body, map_module_member)
               || try_rule(parsers.structs, range_keys::struct_body, map_struct_member)
               || try_rule(parsers.enums, range_keys::enum_body, nullptr)
               || try_rule(parsers.functions, range_keys::function_body, map_statement)
               || try_rule(parsers.external_functions, range_keys::external_function_end, nullptr)
               || map_statement(tokens, current_token_index, to_token_index, results, context);
    }

    std::vector<parsed_ranges> &parser::first_mapping_pass() {
        _code_map.clear();
        if (!_tokens.empty()) {
            map_scope(_tokens, 0, _tokens.size() - 1, _code_map, _context, map_module_member);
        }
        return _code_map;
    }

    static void parse_map(std::vector<parsed_ranges> &captured_information, const std::vector<language_token> &tokens, compile_context &context, parsed_ranges *parent = nullptr, module_definition *parent_module = nullptr, type_definition *parent_type = nullptr) {
        auto &program_structure = context.get_program_structure();
        std::vector<parsed_ranges> scope_level_statements;

        for (auto &result: captured_information) {
            if (result.type_key == range_keys::struct_type_key) {
                auto struct_result = result.get_captured_range(range_keys::struct_name);
                if (struct_result) {
                    auto &struct_information = struct_result.value();

                    auto &original_token = tokens[struct_information.from_token_index];
                    auto name = original_token.text;

                    if (parent_module != nullptr) {
                        name = path_utils::remove_global_prefix(parent_module->full_path + spelling::modules::module_seperator + name);
                    }

                    if (program_structure.contains_type_definition(name)) {
                        context.log_error(original_token.line, original_token.column, "Struct with name already exists.");
                        return;
                    }

                    auto new_type = type_definition::create(name, nullptr);
                    auto added_type = program_structure.add_type_definition(new_type);
                    added_type->related_token_capture = &result;

                    parse_map(result.child_results, tokens, context, &result, parent_module, added_type);;
                } else {
                    auto &original_token = tokens[result.range_from_index];
                    context.log_error(original_token.line, original_token.column, "Error during parsing of struct.");
                }
            }

            if (result.type_key == range_keys::module_type_key) {
                auto module_result = result.get_captured_range((range_keys::module_name));

                if (module_result) {
                    auto &module_name = tokens[module_result.value().from_token_index].text;
                    module_definition *added_module = nullptr;

                    if (parent_module == program_structure.get_global_module()) {
                        added_module = program_structure.add_module_definition(module_name);
                    } else {
                        auto full_path = parent_module->full_path + spelling::modules::module_seperator + module_name;
                        added_module = program_structure.add_module_definition(full_path);
                    }

                    added_module->related_token_capture = &result;
                    parse_map(result.child_results, tokens, context, &result, added_module);
                }
            }

            if (result.type_key == range_keys::function_type_key) {
                auto function_result = result.get_captured_range((range_keys::function_name));
                auto body_result = result.get_captured_range(range_keys::function_body);

                function_definition *created_function = nullptr;

                if (function_result) {
                    auto &function_name = tokens[function_result.value().from_token_index].text;

                    if (parent_module == nullptr) continue;

                    //parent could be null in case we have a function definition in the global scope
                    if (parent == nullptr || parent->type_key == range_keys::module_type_key) {
                        //it's a function in a module or the global scope!
                        cstring full_function_name = cstring::empty();

                        //if the parent module has no path, then it's a global module.
                        if (parent_module->full_path == cstring::empty()) {
                            full_function_name = function_name;
                        } else {
                            full_function_name = parent_module->full_path + spelling::modules::module_seperator + function_name;
                        }

                        function_definition func_def = function_definition::create(full_function_name, false);
                        func_def.related_token_capture = &result;
                        created_function = program_structure.add_function_to_module(parent_module->full_path, func_def);
                        created_function->related_token_capture = &result;
                    } else if (parent->type_key == range_keys::struct_type_key) {
                        //it's a function/method in a struct!
                        auto struct_result = parent->get_captured_range(range_keys::struct_name);

                        if (struct_result) {
                            auto &struct_information = struct_result.value();
                            auto &original_struct_token = tokens[struct_information.from_token_index];
                            auto struct_full_path = parent_type->full_path;
                            auto full_function_name = struct_full_path + spelling::modules::module_seperator + function_name;

                            function_definition func_def = function_definition::create(full_function_name, true);
                            func_def.related_token_capture = &result;
                            created_function = program_structure.add_function_to_type(struct_full_path, func_def);
                            created_function->related_token_capture = &result;
                        }
                    }
                }

                if (created_function && !function_parser::parse(tokens, result, context, *created_function)) {
                    context.log_error(0, 0, "Could not parse function body");
                }
            }

            bool is_statement = (result.type_key == range_keys::statement_type_key
                 || result.type_key == range_keys::for_type_key
                 || result.type_key == range_keys::while_type_key
                 || result.type_key == range_keys::if_type_key);

            if ((parent == nullptr || parent->type_key == range_keys::module_type_key) && is_statement) {
                scope_level_statements.push_back(result);
            } else {
                if (is_statement) {
                    context.log_error(0, 0, "Statement expressions are not allowed in this scope.");
                } else {
                    context.log_error(0, 0, "Unexpected token in scope.");
                }
            }
        }

        if (!scope_level_statements.empty()) {
            parent_module->module_statements.append_range(scope_level_statements);
        }
    }

    void parser::second_parsing_pass() {
        auto &ps = _context.get_program_structure();
        parse_map(_code_map, _tokens, _context, nullptr, ps.get_global_module());
    }
} // shade
