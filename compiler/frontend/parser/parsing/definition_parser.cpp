//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "definition_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/path_utils.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../meta/attribute_instance.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/layout_state.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/source_range.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/range_keys.hpp"
#include "attributes/attribute_context.hpp"
#include "attributes/attribute_target.hpp"
#include "attributes/external_declaration.hpp"

#include "attribute_parser.hpp"
#include "body_parser.hpp"
#include "constant_expression_parser.hpp"
#include "enum_parser.hpp"
#include "error_marker.hpp"
#include "expression_parser.hpp"
#include "function_parser.hpp"
#include "generic_parameter_parser.hpp"
#include "host_type.hpp"
#include "instance_parser.hpp"
#include "struct_parser.hpp"
#include "token_utils.hpp"
#include "type_expression_parser.hpp"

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

    /// The attributes before a declaration, of which the arguments still have to be parsed.
    struct registered_attributes {
        std::span<const parsed_ranges> ranges;
        std::vector<attribute_instance> attributes;
        const parsed_ranges *declaration;
        attribute_target target;
        module_definition *module;
        function_definition *function = nullptr;
        /// The struct or enum, or the struct that contains the field.
        type_definition *type = nullptr;
        /// Only set for a field or a variable of a module: the first token of its declaration. The variable itself is registered later.
        std::optional<size_t> variable_token_index;
    };

    struct registered_definitions {
        std::vector<registered_type> types;
        /// The enums of which the names still have to be parsed.
        std::vector<type_definition *> enums;
        std::vector<registered_function> functions;
        std::vector<registered_attributes> attributes;
        /// Everything that has been registered, in the order of the source, including each part of a module.
        std::vector<error_marker::located_definition> all;
    };

    static cstring get_full_path(const cstring &parent_path, const cstring &name) {
        return path_utils::remove_global_prefix(parent_path + spelling::modules::module_separator + name);
    }

    /// The token with the name of a module, struct or enum. Logs an error and returns nullptr if it is not a valid identifier.
    static const language_token *get_valid_name(const parsed_ranges &construct, const std::string_view name_key, const std::vector<language_token> &tokens, compile_context &context) {
        const auto name_range = construct.get_captured_range(name_key);
        const auto &name_token = tokens[name_range ? name_range->from_token_index : construct.range_from_index];

        if (name_range && token_utils::is_identifier(name_token)) {
            return &name_token;
        }

        context.log_error(name_token.position, "Invalid name. Expected an identifier.");

        return nullptr;
    }

    static bool is_module_statement(const parsed_ranges &construct) {
        for (const std::string_view statement_key : {
                 range_keys::statement_type_key, range_keys::if_type_key, range_keys::if_else_type_key, range_keys::else_type_key,
                 range_keys::for_type_key, range_keys::foreach_type_key, range_keys::while_type_key, range_keys::raw_type_key
             }) {
            if (construct.type_key == statement_key) {
                return true;
            }
        }
        return false;
    }

    /// Empty if the construct is not a function, constructor or destructor.
    static std::optional<function_kind> get_function_kind(const parsed_ranges &construct) {
        if (construct.type_key == range_keys::function_type_key || construct.type_key == range_keys::external_function_type_key) {
            return function_kind::function;
        }

        if (construct.type_key == range_keys::constructor_type_key) {
            return function_kind::constructor;
        }

        if (construct.type_key == range_keys::destructor_type_key) {
            return function_kind::destructor;
        }

        return std::nullopt;
    }

    /// The first token of a field or a variable of a module. Empty if the construct is something else.
    static std::optional<size_t> find_variable_declaration(const parsed_ranges &construct, const std::vector<language_token> &tokens, const bool is_in_struct) {
        const auto statement_range = construct.type_key == range_keys::statement_type_key ? construct.get_captured_range(range_keys::statement_expression) : std::nullopt;

        if (!statement_range) {
            return std::nullopt;
        }

        //the last token of the range is the `;`
        const token_part statement = {statement_range->from_token_index, statement_range->to_token_index};
        //every statement in a struct is a field
        const bool is_declaration = is_in_struct ? !statement.is_empty() : expression_parser::find_declared_name(tokens, statement).has_value();

        return is_declaration ? std::optional(statement.from_token_index) : std::nullopt;
    }

    /// What an attribute before this declaration is used for. Everything that is not a definition of its own is a variable or field.
    static attribute_target get_attribute_target(const parsed_ranges &declaration, const bool is_in_struct) {
        if (const auto kind = get_function_kind(declaration)) {
            if (*kind == function_kind::constructor) {
                return attribute_target::constructor;
            }

            if (*kind == function_kind::destructor) {
                return attribute_target::destructor;
            }

            return is_in_struct ? attribute_target::method : attribute_target::function;
        }

        if (declaration.type_key == range_keys::struct_type_key) {
            return attribute_target::struct_type;
        }

        if (declaration.type_key == range_keys::enum_type_key) {
            return attribute_target::enum_type;
        }

        if (declaration.type_key == range_keys::module_type_key) {
            return attribute_target::module;
        }

        return is_in_struct ? attribute_target::field : attribute_target::module_variable;
    }

    /// Registers the attributes before a construct that is not a function. Returns nullptr if there are none, or if they are not before a declaration.
    static registered_attributes *register_attributes(const std::span<const parsed_ranges> ranges, const parsed_ranges &construct, const std::vector<language_token> &tokens, compile_context &context, module_definition &parent_module, type_definition *parent_type, registered_definitions &definitions) {
        if (ranges.empty()) {
            return nullptr;
        }

        const auto variable_token_index = find_variable_declaration(construct, tokens, parent_type != nullptr);

        if (!variable_token_index && is_module_statement(construct)) {
            attribute_parser::report_wrong_place(tokens, ranges, context);
            return nullptr;
        }

        const auto target = get_attribute_target(construct, parent_type != nullptr);

        definitions.attributes.push_back({
            .ranges = ranges,
            .attributes = attribute_parser::parse_names(tokens, ranges, {.target = target, .ranges = construct}, context),
            .declaration = &construct,
            .target = target,
            .module = &parent_module,
            .type = parent_type,
            .variable_token_index = variable_token_index
        });

        return &definitions.attributes.back();
    }

    /// Reports a name that a definition of another kind already has. The new definition must still be registered, so that code that uses it gives no further errors.
    static void report_name_of_other_kind(const parsed_ranges &construct, const language_token &name_token, const cstring &full_path, compile_context &context) {
        auto &program_structure = context.get_program_structure();

        if (construct.type_key != range_keys::module_type_key && program_structure.contains_module_definition(full_path)) {
            context.log_error(name_token.position, "This name is already used for a module.");
        } else if (const auto types = program_structure.get_type_definitions(full_path); !types.empty() && construct.type_key != range_keys::struct_type_key && construct.type_key != range_keys::enum_type_key) {
            context.log_error(name_token.position, types.front()->is_enum ? "This name is already used for an enum." : "This name is already used for a struct.");
        } else if (!get_function_kind(construct) && construct.type_key != range_keys::statement_type_key && program_structure.contains_function_definition(full_path)) {
            //a function with the name of a variable is reported together with the rest of its signature
            context.log_error(name_token.position, "This name is already used for a function.");
        }
    }

    /// Adds a module-level statement such as `const i32 a = 1;` to the variables of its module, with an unknown type, so that a constant expression can use it before step 3. See /docs/compiler/parser/constants.md#constants-of-a-module.
    static void register_constant(const parsed_ranges &statement, const std::vector<language_token> &tokens, module_definition &module) {
        const auto statement_range = statement.type_key == range_keys::statement_type_key ? statement.get_captured_range(range_keys::statement_expression) : std::nullopt;

        if (!statement_range || !tokens[statement_range->from_token_index].has_spelling(spelling::types::keyword_constant)) {
            return;
        }

        //the last token of the range is the `;`
        const token_part declaration = {statement_range->from_token_index, statement_range->to_token_index};
        const auto name_index = expression_parser::find_declared_name(tokens, declaration);
        const auto assignments = token_utils::find_assignments(tokens, declaration);
        const bool is_constant_form = name_index && token_utils::is_identifier(tokens[*name_index]) && !assignments.empty() && assignments.front() == *name_index + 1 && tokens[assignments.front()].has_spelling(spelling::variables::assignment);

        if (!is_constant_form) {
            return;
        }

        variable_definition variable;
        variable.name = tokens[*name_index].text;
        variable.name_position = tokens[*name_index].position;
        variable.is_private = statement.contains_key(range_keys::private_keyword);
        variable.declaration_end_token_index = declaration.end_token_index;
        variable.type_declaration = type_expression::create_unknown(declaration.from_token_index, *name_index);
        module.add_variable(variable);
    }

    /// Registers all modules, types and functions in a scope and the scopes in it. The parent type is null outside a struct.
    static void register_definitions(std::vector<parsed_ranges> &constructs, const std::vector<language_token> &tokens, compile_context &context, module_definition &parent_module, type_definition *parent_type, registered_definitions &definitions) {
        auto &program_structure = context.get_program_structure();

        size_t attribute_count = 0;

        for (size_t index = 0; index < constructs.size(); ++index) {
            auto &construct = constructs[index];

            if (construct.type_key == range_keys::attribute_type_key) {
                ++attribute_count;
                continue;
            }

            const auto attribute_ranges = std::span<const parsed_ranges>(constructs).subspan(index - attribute_count, attribute_count);
            const size_t from_token_index = constructs[index - attribute_count].range_from_index;
            const auto kind = get_function_kind(construct);
            auto *const attributes = kind ? nullptr : register_attributes(attribute_ranges, construct, tokens, context, parent_module, parent_type, definitions);
            attribute_count = 0;

            if (construct.type_key == range_keys::struct_type_key) {
                const auto *const name_token = get_valid_name(construct, range_keys::struct_name, tokens, context);

                if (name_token == nullptr) {
                    continue;
                }

                const auto full_path = get_full_path(parent_module.full_path, name_token->text);

                const size_t generic_parameter_count = token_utils::count_generics(tokens, construct.get_captured_range(range_keys::generic_range));
                const auto same_path = program_structure.get_type_definitions(full_path);
                const bool is_name_of_enum = !same_path.empty() && same_path.front()->is_enum;

                //these two types cannot be told apart, so the later one is not registered
                if (is_name_of_enum || program_structure.get_type_definition(full_path, generic_parameter_count) != nullptr) {
                    context.log_error(name_token->position, is_name_of_enum ? "This name is already used for an enum." : "Struct with name already exists.");
                    continue;
                }

                report_name_of_other_kind(construct, *name_token, full_path, context);
                auto struct_definition = type_definition::create(full_path, nullptr);
                struct_definition.generic_parameter_count = generic_parameter_count;
                auto *const added_type = program_structure.add_type_definition(struct_definition);
                added_type->related_token_capture = &construct;
                added_type->name_position = name_token->position;
                added_type->is_private = construct.contains_key(range_keys::private_keyword);
                definitions.types.push_back({&construct, added_type, &parent_module});
                definitions.all.push_back({&construct, added_type, from_token_index});

                if (attributes != nullptr) {
                    attributes->type = added_type;
                    //an attribute can determine the layout, which is needed before the other arguments are parsed
                    added_type->attributes = attributes->attributes;
                }

                register_definitions(construct.child_results, tokens, context, parent_module, added_type, definitions);
            } else if (construct.type_key == range_keys::enum_type_key) {
                const auto *const name_token = get_valid_name(construct, range_keys::enum_name, tokens, context);

                if (name_token == nullptr) {
                    continue;
                }

                const auto full_path = get_full_path(parent_module.full_path, name_token->text);

                if (const auto same_path = program_structure.get_type_definitions(full_path); !same_path.empty()) {
                    context.log_error(name_token->position, same_path.front()->is_enum ? "An enum with this name already exists in this module." : "This name is already used for a struct.");
                    continue;
                }

                report_name_of_other_kind(construct, *name_token, full_path, context);
                auto enum_definition = type_definition::create(full_path, nullptr);
                enum_definition.is_struct = false;
                enum_definition.is_enum = true;
                enum_definition.is_private = construct.contains_key(range_keys::private_keyword);
                auto *const added_type = program_structure.add_type_definition(enum_definition);
                added_type->related_token_capture = &construct;
                added_type->name_position = name_token->position;
                enum_parser::parse_integer_type(tokens, construct, *added_type, context);

                if (const auto generic_range = construct.get_captured_range(range_keys::generic_range)) {
                    const auto &generic_token = tokens[generic_range->from_token_index];
                    context.log_error(generic_token.position, "An enum cannot have generic parameters.");
                }

                definitions.enums.push_back(added_type);
                definitions.all.push_back({&construct, added_type, from_token_index});

                if (attributes != nullptr) {
                    attributes->type = added_type;
                }
            } else if (construct.type_key == range_keys::module_type_key) {
                const auto *const name_token = get_valid_name(construct, range_keys::module_name, tokens, context);

                if (name_token == nullptr) {
                    continue;
                }

                //a module can be opened again: all parts together form one module
                const auto full_path = get_full_path(parent_module.full_path, name_token->text);
                auto *module = program_structure.get_module_definition(full_path);
                const bool is_private = construct.contains_key(range_keys::private_keyword);

                if (module == nullptr) {
                    report_name_of_other_kind(construct, *name_token, full_path, context);
                    module = program_structure.add_module_definition(full_path);
                    module->related_token_capture = &construct;
                    module->name_position = name_token->position;
                    module->is_private = is_private;
                } else if (const bool is_first_part_private = module->related_token_capture->contains_key(range_keys::private_keyword); is_private != is_first_part_private) {
                    context.log_error(name_token->position, is_first_part_private
                        ? cstring(std::format("Every part of a module must have the same visibility, and the first part of this one is marked with `{}`.", spelling::visibility::keyword_private))
                        : cstring(std::format("Every part of a module must have the same visibility, and the first part of this one is not marked with `{}`.", spelling::visibility::keyword_private)));
                    //it is not certain which visibility is meant, so using the module must not give more errors
                    module->is_private = false;
                }

                definitions.all.push_back({&construct, module, from_token_index});
                register_definitions(construct.child_results, tokens, context, *module, nullptr, definitions);
            } else if (kind) {
                const auto name_range = construct.get_captured_range(function_parser::get_name_key(*kind));

                if (!name_range) {
                    continue;
                }

                //the name is validated together with the rest of the signature
                const auto &parent_path = parent_type != nullptr ? parent_type->full_path : parent_module.full_path;
                const auto &name_token = tokens[name_range->from_token_index];
                const auto full_path = get_full_path(parent_path, name_token.text);
                auto definition = function_definition::create(full_path, parent_type != nullptr);
                definition.kind = *kind;
                definition.is_external = construct.type_key == range_keys::external_function_type_key;
                const auto target = get_attribute_target(construct, parent_type != nullptr);
                definition.attributes = attribute_parser::parse_names(tokens, attribute_ranges, {.target = target, .ranges = construct, .function = &definition}, context);

                if (parent_type == nullptr) {
                    external_declaration::check_missing_body(tokens, construct, definition, context);
                }

                if (parent_type == nullptr && symbol_utils::is_valid_identifier(name_token.text)) {
                    report_name_of_other_kind(construct, name_token, full_path, context);
                }

                auto *const added_function = parent_type != nullptr
                                                 ? program_structure.add_function_to_type(*parent_type, definition)
                                                 : program_structure.add_function_to_module(parent_path, definition);
                added_function->related_token_capture = &construct;
                added_function->name_position = name_token.position;
                added_function->is_private = construct.contains_key(range_keys::private_keyword);
                definitions.functions.push_back({&construct, added_function});
                definitions.all.push_back({&construct, added_function, from_token_index});

                if (!attribute_ranges.empty()) {
                    definitions.attributes.push_back({.ranges = attribute_ranges, .attributes = added_function->attributes, .declaration = &construct, .target = target, .module = &parent_module, .function = added_function});
                }
            } else if (parent_type == nullptr && is_module_statement(construct)) {
                parent_module.module_statements.push_back(construct);
                register_constant(construct, tokens, parent_module);
            } else if (construct.type_key != range_keys::statement_type_key) {
                //a statement in a struct is a field, which is parsed when all types are known
                const auto &first_token = tokens[construct.range_from_index];
                context.log_error(first_token.position, "Statements are not allowed in a struct: use a method instead.");
            }
        }

        const auto last_attributes = std::span<const parsed_ranges>(constructs).last(attribute_count);
        const size_t next_token_index = last_attributes.empty() ? tokens.size() : last_attributes.back().range_to_index;

        //if there is something else, pass 1 has reported it, and it can be the declaration
        if (next_token_index == tokens.size() || tokens[next_token_index].has_spelling(spelling::scopes::end_body)) {
            attribute_parser::report_wrong_place(tokens, last_attributes, context);
        }
    }

    /// Stores the place of each definition, because the program structure can exist longer than the tokens.
    static void set_ranges(const std::vector<error_marker::located_definition> &definitions, const std::vector<language_token> &tokens) {
        for (const auto &[ranges, definition, from_token_index] : definitions) {
            const source_range range = {.start = tokens[from_token_index].position, .end = tokens[ranges->range_to_index - 1].position};

            if (auto *const *const module = std::get_if<module_definition *>(&definition)) {
                (*module)->ranges.push_back(range);
            } else if (auto *const *const type = std::get_if<type_definition *>(&definition)) {
                (*type)->range = range;
            } else {
                std::get<function_definition *>(definition)->range = range;
            }
        }
    }

    /// The list in the definition that the attributes belong to. Returns nullptr if the definition was not registered because of an error.
    static std::vector<attribute_instance> *find_attribute_list(const registered_attributes &registered) {
        if (registered.function != nullptr) {
            return &registered.function->attributes;
        }

        if (!registered.variable_token_index) {
            return registered.type != nullptr ? &registered.type->attributes : nullptr;
        }

        auto &variables = registered.type != nullptr ? registered.type->fields : registered.module->variables;
        const auto variable = std::ranges::find(variables, *registered.variable_token_index, [](const variable_definition &candidate) { return candidate.type_declaration.token_index_from; });

        return variable != variables.end() ? &variable->attributes : nullptr;
    }

    /// Parses the arguments of all attributes, and stores the attributes in their definitions and in the instances that already exist.
    static void parse_attributes(std::vector<registered_attributes> &all_attributes, const std::vector<language_token> &tokens, compile_context &context) {
        for (auto &registered : all_attributes) {
            //the types between the parentheses have been added there
            if (registered.target == attribute_target::struct_type && registered.type != nullptr) {
                registered.attributes = registered.type->attributes;
            }

            const attribute_declaration declaration = {.target = registered.target, .ranges = *registered.declaration, .function = registered.function};
            attribute_parser::parse_arguments(tokens, registered.ranges, registered.attributes, *registered.module, declaration, context);

            if (auto *const attributes = find_attribute_list(registered)) {
                *attributes = registered.attributes;
            }
        }

        for (auto *const type : context.get_program_structure().get_types()) {
            if (type->generic_type == nullptr) {
                continue;
            }

            type->attributes = type->generic_type->attributes;

            for (auto &&[field, generic_field] : std::views::zip(type->fields, type->generic_type->fields)) {
                field.attributes = generic_field.attributes;
            }
        }
    }

    /// Parses the generic parameters of a struct. An invalid one has been logged, and is left out.
    static void parse_generic_parameters(const registered_type &type, const std::vector<language_token> &tokens, compile_context &context) {
        const auto generic_range = type.ranges->get_captured_range(range_keys::generic_range);

        if (!generic_range) {
            return;
        }

        generic_parameter_parser::placeholders parameters;
        generic_parameter_parser::parse(tokens, *generic_range, context, type.module->full_path, nullptr, parameters);
        type.definition->set_generic_parameters(parameters);
    }

    static bool has_other_kind_of_definition(const cstring &full_path, const program_structure &program_structure) {
        return program_structure.contains_module_definition(full_path) || program_structure.contains_type_definition(full_path) || program_structure.contains_function_definition(full_path);
    }

    /// Reports a name that an earlier variable of the module, or a definition of another kind, already has. The type of the variable is then unknown, because it is not certain which definition the rest of the code means.
    static void report_name_conflict(module_definition &module, variable_definition &variable, const parsed_ranges &statement, const language_token &name_token, compile_context &context) {
        const size_t name_index = variable.type_declaration.token_index_to;
        const auto full_path = get_full_path(module.full_path, variable.name);
        //a constant is registered before the variables around it, so only an earlier declaration has the conflict
        const bool is_name_of_variable = module.has_variable_before(variable.name, name_index);

        if (is_name_of_variable) {
            context.log_error(name_token.position, "A variable with this name already exists in this module.");
        } else {
            report_name_of_other_kind(statement, name_token, full_path, context);
        }

        if (is_name_of_variable || has_other_kind_of_definition(full_path, context.get_program_structure())) {
            variable.type_declaration.is_valid = false;
            //a conflict with a function is reported at the function, but the variable and its module have the error as well
            variable.has_errors = true;
            module.has_errors = true;
        }
    }

    /// Adds the variables that are declared directly in a module, without their initial values, and completes the types of the constants that step 1 has added. A declaration that has another error than its type or a name that is in use is reported when the statement is parsed.
    static void register_variables(module_definition &module, const std::vector<language_token> &tokens, compile_context &context) {
        const auto &program_structure = context.get_program_structure();
        std::vector<variable_definition> variables_of_unknown_type;

        for (const auto &statement : module.module_statements) {
            const auto statement_range = statement.get_captured_range(range_keys::statement_expression);

            if (!statement_range) {
                continue;
            }

            //the last token of the range is the `;`
            const token_part declaration = {statement_range->from_token_index, statement_range->to_token_index};
            const auto name_index = expression_parser::find_declared_name(tokens, declaration);

            if (!name_index || !token_utils::is_identifier(tokens[*name_index])) {
                continue;
            }

            const auto &name_token = tokens[*name_index];

            //see /docs/compiler/parser/constants.md#constants-of-a-module
            if (auto *const registered_variable = module.find_variable_at(name_token.text, *name_index)) {
                if (registered_variable->constant_state == layout_state::unknown) {
                    constant_expression_parser::parse_constant_type(tokens, *registered_variable, context);
                }

                if (registered_variable->type_declaration.is_valid) {
                    report_name_conflict(module, *registered_variable, statement, name_token, context);
                }

                continue;
            }

            const bool is_type_inferred = tokens[declaration.from_token_index].has_spelling(spelling::variables::keyword_auto_type);
            //the type follows from the initial value, which can use everything in the program
            const auto type = is_type_inferred ? type_expression::create_unknown(declaration.from_token_index, *name_index)
                                               : type_expression_parser::parse(tokens, declaration.from_token_index, *name_index - 1, context, module.full_path);

            variable_definition variable;
            variable.is_type_inferred = is_type_inferred;
            variable.name = name_token.text;
            variable.name_position = name_token.position;
            variable.is_private = statement.contains_key(range_keys::private_keyword);
            variable.declaration_end_token_index = declaration.end_token_index;
            //only a declaration that step 1 has added can be a constant
            variable.constant_state = layout_state::known;

            if (!type) {
                variable.type_declaration = type_expression::create_unknown(declaration.from_token_index, *name_index);
                variables_of_unknown_type.push_back(variable);
                continue;
            }

            variable.type_declaration = *type;
            variable.type_declaration.token_index_to = *name_index;
            report_name_conflict(module, variable, statement, name_token, context);
            module.add_variable(variable);
        }

        //these statements can also be something else, such as an expression without an operator
        for (const auto &variable : variables_of_unknown_type) {
            if (module.find_variable(variable.name) == nullptr && !has_other_kind_of_definition(get_full_path(module.full_path, variable.name), program_structure)) {
                module.add_variable(variable);
            }
        }
    }

    static std::string_view get_message_for_same_function(const function_kind kind) {
        switch (kind) {
            case function_kind::constructor:
                return "A constructor with the same parameter types already exists in this struct.";
            case function_kind::destructor:
                return "This struct already has a destructor.";
            case function_kind::function:
                break;
        }
        return "A function with this name and the same parameter types already exists.";
    }

    /// Reports functions that cannot be told apart from an earlier one. Must be called when the signatures of all functions are known.
    static void report_same_functions(const std::vector<registered_function> &functions, const std::vector<language_token> &tokens, compile_context &context) {
        //structs with the same name can have the same path for their methods, so the struct is a part of the key as well
        std::set<std::tuple<const type_definition *, std::string, std::string>> earlier_functions;

        for (const auto &[ranges, definition] : functions) {
            const bool is_only_one = context.get_program_structure().get_function_definitions(definition->full_path).size() == 1;

            if (is_only_one || !definition->is_signature_valid) {
                continue;
            }

            const bool is_new = earlier_functions.emplace(definition->related_type, definition->full_path.to_std_string(), type_checker::get_parameter_key(*definition)).second;

            if (!is_new) {
                const auto &name_token = tokens[ranges->get_captured_range(function_parser::get_name_key(definition->kind))->from_token_index];
                context.log_error(name_token.position, get_message_for_same_function(definition->kind));
            }
        }
    }

    /// Parses the module-level statements of all modules in the order of the source. A variable that is declared with `var` has its type from then on.
    static void parse_module_statements(const std::vector<module_definition *> &modules, const std::vector<language_token> &tokens, compile_context &context) {
        struct module_statement {
            module_definition *module;
            const parsed_ranges *ranges;
        };

        std::vector<module_statement> statements;

        for (auto *const module : modules) {
            module->ast = std::make_shared<std::vector<ast_node>>();

            for (const auto &ranges : module->module_statements) {
                statements.push_back({module, &ranges});
            }
        }

        std::ranges::sort(statements, {}, [](const module_statement &statement) { return statement.ranges->range_from_index; });

        //an `else` must stay with its `if`, so everything between two other modules is parsed as one body
        for (const auto &part : statements | std::views::chunk_by([](const module_statement &first, const module_statement &second) { return first.module == second.module; })) {
            auto *const module = part.front().module;
            const std::span<const parsed_ranges> body = {part.front().ranges, part.size()};
            module->ast->append_range(body_parser::parse_body(body, tokens, context, host_type::module, module, false));
        }

        for (auto *const module : modules) {
            for (size_t index = 0; index < module->variables.size(); ++index) {
                variable_definition::set_offset(module->variables, index);
            }
        }
    }

    void definition_parser::parse(const std::vector<language_token> &tokens, std::vector<parsed_ranges> &code_map, compile_context &context) {
        //declaration order does not matter in the language, so each step needs the complete result of the previous one.
        registered_definitions definitions;
        register_definitions(code_map, tokens, context, *context.get_program_structure().get_global_module(), nullptr, definitions);
        set_ranges(definitions.all, tokens);

        for (const auto &type : definitions.types) {
            parse_generic_parameters(type, tokens, context);
        }

        auto &instances = context.get_program_structure().get_instance_queue();
        instances.tokens = &tokens;

        for (auto *const enum_definition : definitions.enums) {
            enum_parser::complete_entries(tokens, *enum_definition, context);
        }

        for (const auto &type : definitions.types) {
            struct_parser::complete_fields(tokens, *type.definition, context);
        }

        instances.are_fields_known = true;
        instance_parser::fill_instances(context);

        for (const auto &type : definitions.types) {
            struct_parser::complete_layout(tokens, *type.definition, context);
        }

        std::vector<module_definition *> modules = {context.get_program_structure().get_global_module()};
        modules.append_range(context.get_program_structure().get_modules());

        for (auto *const module : modules) {
            register_variables(*module, tokens, context);
        }

        for (auto *const module : modules) {
            for (auto &variable : module->variables) {
                if (variable.constant_state == layout_state::unknown) {
                    (void) constant_expression_parser::complete_constant(tokens, variable, context);
                }
            }
        }

        parse_attributes(definitions.attributes, tokens, context);

        auto &functions = definitions.functions;

        std::erase_if(functions, [&tokens, &context](const registered_function &function) {
            return !function_parser::parse_signature(tokens, *function.ranges, context, *function.definition);
        });
        report_same_functions(functions, tokens, context);

        for (const auto &type : definitions.types) {
            attribute_parser::check_methods(*type.definition, context);
        }

        instances.are_signatures_known = true;
        instance_parser::fill_instances(context);

        for (const auto &type : definitions.types) {
            struct_parser::parse_default_lists(tokens, context, *type.definition);
        }

        for (const auto &function : functions) {
            function_parser::parse_default_lists(tokens, context, *function.definition);
        }

        instances.are_default_values_known = true;
        instance_parser::fill_instances(context);

        parse_module_statements(modules, tokens, context);

        for (const auto &function : functions) {
            if (!function.definition->is_external) {
                function_parser::parse_body(tokens, *function.ranges, context, *function.definition);
            }
        }

        //the body of an instance is only parsed if its template has no errors
        error_marker::mark_all(definitions.all, tokens, context);

        //all other code has been parsed, so all instances that it uses first are known
        instance_parser::parse_used_functions(context);

        //an error in an instance also belongs to the code that uses it
        error_marker::mark_all(definitions.all, tokens, context);
    }
} // shade
