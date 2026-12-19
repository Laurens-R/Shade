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
#include "symbol_utils.hpp"
#include "../lang/path_utils.hpp"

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

    /// A function that has been registered, but of which the signature and the body still have to be parsed.
    struct registered_function {
        const parsed_ranges *ranges;
        function_definition *definition;
    };

    static cstring get_full_path(const cstring &parent_path, const cstring &name) {
        return path_utils::remove_global_prefix(parent_path + spelling::modules::module_seperator + name);
    }

    /// The token with the name of a module or struct. Logs an error and returns nullptr if it is not a valid identifier.
    static const language_token *get_valid_name(const parsed_ranges &construct, const char *name_key, const std::vector<language_token> &tokens, compile_context &context) {
        const auto name_range = construct.get_captured_range(name_key);
        const auto &name_token = tokens[name_range ? name_range->from_token_index : construct.range_from_index];

        if (name_range && name_token.kind == token_kind::name && symbol_utils::is_valid_identifier(name_token.text)) return &name_token;

        context.log_error(name_token.line, name_token.column, "Invalid name. Expected an identifier.");
        return nullptr;
    }

    static bool is_module_statement(const parsed_ranges &construct) {
        for (const auto *statement_key : {
                 range_keys::statement_type_key, range_keys::if_type_key, range_keys::if_else_type_key, range_keys::else_type_key,
                 range_keys::for_type_key, range_keys::foreach_type_key, range_keys::while_type_key, range_keys::raw_type_key
             }) {
            if (construct.type_key == statement_key) return true;
        }
        return false;
    }

    /// Logs an error for a construct that is in the code map, but that cannot be registered.
    static void report_unregistered_construct(const parsed_ranges &construct, const std::vector<language_token> &tokens, compile_context &context) {
        const auto &first_token = tokens[construct.range_from_index];

        //a `;` without a statement does nothing
        if (construct.type_key == range_keys::statement_type_key && first_token.has_spelling(spelling::actions::end_of_statement)) return;

        const char *message = "This declaration is not supported yet.";
        if (construct.type_key == range_keys::statement_type_key) {
            message = "Fields are not supported yet, and other statements are not allowed in a struct.";
        } else if (is_module_statement(construct)) {
            message = "Statements are not allowed in a struct: use a method instead.";
        }

        context.log_error(first_token.line, first_token.column, message);
    }

    /// Registers all modules, types and functions in a scope and the scopes in it. The parent type is null outside a struct.
    static void register_definitions(std::vector<parsed_ranges> &constructs, const std::vector<language_token> &tokens, compile_context &context, module_definition &parent_module, type_definition *parent_type, std::vector<registered_function> &functions) {
        auto &program_structure = context.get_program_structure();

        for (auto &construct : constructs) {
            if (construct.type_key == range_keys::struct_type_key) {
                const auto *name_token = get_valid_name(construct, range_keys::struct_name, tokens, context);
                if (name_token == nullptr) continue;

                const auto full_path = get_full_path(parent_module.full_path, name_token->text);
                if (program_structure.contains_type_definition(full_path)) {
                    context.log_error(name_token->line, name_token->column, "Struct with name already exists.");
                    continue;
                }

                auto *added_type = program_structure.add_type_definition(type_definition::create(full_path, nullptr));
                added_type->related_token_capture = &construct;
                register_definitions(construct.child_results, tokens, context, parent_module, added_type, functions);
            } else if (construct.type_key == range_keys::module_type_key) {
                const auto *name_token = get_valid_name(construct, range_keys::module_name, tokens, context);
                if (name_token == nullptr) continue;

                //a module can be opened again: all parts together form one module
                const auto full_path = get_full_path(parent_module.full_path, name_token->text);
                auto *module = program_structure.get_module_definition(full_path);
                if (module == nullptr) {
                    module = program_structure.add_module_definition(full_path);
                    module->related_token_capture = &construct;
                }

                register_definitions(construct.child_results, tokens, context, *module, nullptr, functions);
            } else if (construct.type_key == range_keys::function_type_key) {
                const auto name_range = construct.get_captured_range(range_keys::function_name);
                if (!name_range) continue;

                //the name is validated together with the rest of the signature
                const auto &parent_path = parent_type != nullptr ? parent_type->full_path : parent_module.full_path;
                const auto definition = function_definition::create(get_full_path(parent_path, tokens[name_range->from_token_index].text), parent_type != nullptr);

                auto *added_function = parent_type != nullptr
                                           ? program_structure.add_function_to_type(parent_path, definition)
                                           : program_structure.add_function_to_module(parent_path, definition);
                added_function->related_token_capture = &construct;
                functions.push_back({&construct, added_function});
            } else if (parent_type == nullptr && is_module_statement(construct)) {
                parent_module.module_statements.push_back(construct);
            } else {
                report_unregistered_construct(construct, tokens, context);
            }
        }
    }

    void parser::second_parsing_pass() {
        //declaration order does not matter in the language, so each step needs the complete result of the previous one.
        std::vector<registered_function> functions;
        register_definitions(_code_map, _tokens, _context, *_context.get_program_structure().get_global_module(), nullptr, functions);

        std::erase_if(functions, [this](const registered_function &function) {
            return !function_parser::parse_signature(_tokens, *function.ranges, _context, *function.definition);
        });

        for (const auto &function : functions) {
            function_parser::parse_body(_tokens, *function.ranges, _context, *function.definition);
        }
    }
} // shade
