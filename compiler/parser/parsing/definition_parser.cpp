//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "definition_parser.hpp"

#include "../../lang/path_utils.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_definition.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "functionparser.hpp"
#include "generic_parameter_parser.hpp"
#include "structparser.hpp"
#include "symbol_utils.hpp"

namespace shade {
    /// A function that has been registered, but of which the signature and the body still have to be parsed.
    struct registered_function {
        const parsed_ranges *ranges;
        function_definition *definition;
    };

    /// A struct that has been registered, but of which the generic parameters and fields still have to be parsed.
    struct registered_type {
        const parsed_ranges *ranges;
        type_definition *definition;
        const module_definition *module;
    };

    struct registered_definitions {
        std::vector<registered_type> types;
        std::vector<registered_function> functions;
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

        context.log_error(first_token.line, first_token.column, is_module_statement(construct)
                                                                    ? "Statements are not allowed in a struct: use a method instead."
                                                                    : "This declaration is not supported yet.");
    }

    /// Registers all modules, types and functions in a scope and the scopes in it. The parent type is null outside a struct.
    static void register_definitions(std::vector<parsed_ranges> &constructs, const std::vector<language_token> &tokens, compile_context &context, module_definition &parent_module, type_definition *parent_type, registered_definitions &definitions) {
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
                definitions.types.push_back({&construct, added_type, &parent_module});
                register_definitions(construct.child_results, tokens, context, parent_module, added_type, definitions);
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

                register_definitions(construct.child_results, tokens, context, *module, nullptr, definitions);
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
                definitions.functions.push_back({&construct, added_function});
            } else if (parent_type == nullptr && is_module_statement(construct)) {
                parent_module.module_statements.push_back(construct);
            } else if (construct.type_key != range_keys::statement_type_key) {
                //a statement in a struct is a field, which is parsed when all types are known
                report_unregistered_construct(construct, tokens, context);
            }
        }
    }

    /// Parses the generic parameters of a struct. An invalid one has been logged, and is left out.
    static void parse_generic_parameters(const registered_type &type, const std::vector<language_token> &tokens, compile_context &context) {
        const auto generic_range = type.ranges->get_captured_range(range_keys::generic_range);
        if (!generic_range) return;

        generic_parameter_parser::placeholders parameters;
        generic_parameter_parser::parse(tokens, *generic_range, context, type.module->full_path, nullptr, parameters);
        type.definition->set_generic_parameters(parameters);
    }

    void definition_parser::parse(const std::vector<language_token> &tokens, std::vector<parsed_ranges> &code_map, compile_context &context) {
        //declaration order does not matter in the language, so each step needs the complete result of the previous one.
        registered_definitions definitions;
        register_definitions(code_map, tokens, context, *context.get_program_structure().get_global_module(), nullptr, definitions);

        for (const auto &type : definitions.types) parse_generic_parameters(type, tokens, context);
        for (const auto &type : definitions.types) struct_parser::parse_fields(tokens, *type.ranges, context, *type.definition);
        for (const auto &type : definitions.types) struct_parser::finish_layout(tokens, *type.ranges, context, *type.definition);

        auto &functions = definitions.functions;

        std::erase_if(functions, [&tokens, &context](const registered_function &function) {
            return !function_parser::parse_signature(tokens, *function.ranges, context, *function.definition);
        });

        for (const auto &function : functions) {
            function_parser::parse_body(tokens, *function.ranges, context, *function.definition);
        }
    }
} // shade
