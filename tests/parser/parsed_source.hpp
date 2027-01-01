//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_PARSED_SOURCE_HPP
#define SHADE_PARSED_SOURCE_HPP

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/function_type.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "../lexer/tokenize.hpp"

/// Source code that has been through both passes of the parser, together with everything the results refer to.
struct parsed_source {
    shade::compile_context context;
    std::vector<shade::language_token> tokens;
    shade::parser parser;

    explicit parsed_source(const shade::cstring &source)
        : parsed_source([&source](shade::compile_context &context) { return tokenize(source, context); }) {
    }

    /// The parameter makes the tokens, which can come from several files.
    explicit parsed_source(const std::function<std::vector<shade::language_token>(shade::compile_context &)> &load)
        : tokens(load(context)), parser(context, tokens) {
        parser.first_mapping_pass();
        parser.second_parsing_pass();
        expect_marks_match_errors();
    }

    parsed_source(const parsed_source &) = delete;
    parsed_source &operator=(const parsed_source &) = delete;

    shade::function_definition *get_function(const std::string_view path) {
        return context.get_program_structure().get_function_definition(path);
    }

    /// The path of the global module is empty.
    shade::module_definition *get_module(const std::string_view path) {
        return context.get_program_structure().get_module_definition(path);
    }

    /// Every definition with an error has a mark, and without errors there are none. This must hold for every source.
    void expect_marks_match_errors() {
        auto &program_structure = context.get_program_structure();
        const auto is_marked = [](const auto &definition) { return definition.has_errors; };
        const auto has_invalid_node = [](const auto &definition) {
            return definition.ast != nullptr && std::ranges::any_of(*definition.ast, [](const shade::ast_node &node) { return node.node_state != shade::ast_node_state::ok; });
        };

        std::vector<shade::module_definition *> modules = {program_structure.get_global_module()};
        modules.append_range(program_structure.get_modules());
        bool has_mark = false;

        for (const auto *const module : modules) {
            has_mark = has_mark || module->has_errors;
            EXPECT_TRUE(module->has_errors || (!has_invalid_node(*module) && std::ranges::none_of(module->variables, is_marked))) << "module " << module->full_path.to_c_string();
        }

        for (const auto *const type : program_structure.get_types()) {
            has_mark = has_mark || type->has_errors;
            EXPECT_TRUE(type->has_errors || std::ranges::none_of(type->fields, is_marked)) << type->full_path.to_c_string();
        }

        for (const auto *const function : program_structure.get_functions()) {
            has_mark = has_mark || function->has_errors;
            const bool has_marked_part = std::ranges::any_of(function->arguments, is_marked) || std::ranges::any_of(function->variables, is_marked);
            EXPECT_TRUE(function->has_errors || (function->is_signature_valid && !has_invalid_node(*function) && !has_marked_part)) << function->full_path.to_c_string();
        }

        EXPECT_EQ(has_mark, !context.get_errors().empty()) << describe_errors();
    }

    /// All error messages with their position, to show when a test fails.
    std::string describe_errors() const {
        std::string result;

        for (const auto &error : context.get_errors()) {
            result += std::to_string(error.position.line) + ":" + std::to_string(error.position.column) + " " + error.message.to_c_string() + "\n";
        }

        return result;
    }

    /// Whether there is at least one error, and all of them have a position.
    bool has_only_errors_with_position() const {
        for (const auto &error : context.get_errors()) {
            if (error.position.line == 0 || error.position.column == 0) {
                return false;
            }
        }
        return !context.get_errors().empty();
    }
};

/// Expects exactly these errors, as `describe_errors` writes them. An empty text means that there must be no errors.
inline void expect_errors(const std::string_view code, const std::string_view errors) {
    SCOPED_TRACE(code);
    const parsed_source source(code);
    EXPECT_EQ(source.describe_errors(), errors);
}

/// The message of the only error in the source, which must have a position. There must be at least one error.
inline std::string get_only_error_message(const parsed_source &source) {
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();

    return source.context.get_errors().front().message.to_c_string();
}

/// Writes a type with everything in it, such as `const ref m::box<i32>[4][]` or `ref func(i32) -> bool`.
inline std::string describe_type(const shade::type_expression &type) {
    if (!type.is_valid) {
        return "<invalid type>";
    }

    if (type.is_void()) {
        return "<void>";
    }

    if (type.is_raw_address()) {
        return type.is_const ? "const ptr" : "ptr";
    }

    const auto describe_list = [](const std::vector<shade::type_expression> &types) {
        std::string list;

        for (const auto &item : types) {
            list += (list.empty() ? "" : ", ") + describe_type(item);
        }

        return list;
    };

    //the modifiers of an array belong to its elements or to the array, and the compiler already knows how to write them
    if (type.is_array()) {
        return type.get_name().to_std_string();
    }

    std::string result;

    if (type.is_owned) {
        result += "owned ";
    }

    if (type.is_const) {
        result += "const ";
    }

    if (type.is_ref) {
        result += "ref ";
    }

    for (size_t index = 0; index < type.pointer_count; ++index) {
        result += "ptr ";
    }

    if (type.is_function()) {
        result += "func(" + describe_list(type.function->parameter_types) + ")";

        if (!type.function->return_type.is_void()) {
            result += " -> " + describe_type(type.function->return_type);
        }
    } else {
        result += type.type->full_path.to_c_string();
    }

    if (!type.generic_arguments.empty()) {
        result += "<" + describe_list(type.generic_arguments) + ">";
    }

    return result;
}

/// Writes the type of a node, or `<unknown>` if it has none.
inline std::string describe_type_of(const shade::ast_node &node) {
    return node.related_type_expression == nullptr ? "<unknown>" : describe_type(*node.related_type_expression);
}

inline std::string describe_node(const shade::ast_node &node);

/// Writes a number of nodes, separated by spaces. `get_node` gives the node at an index.
std::string describe_nodes(const size_t node_count, const auto &get_node) {
    std::string result;

    for (size_t index = 0; index < node_count; ++index) {
        result += (index == 0 ? "" : " ") + describe_node(get_node(index));
    }

    return result;
}

/// Writes a node in prefix notation, together with everything in it:
/// - `a + g(1)` becomes `(+ a g[1])`, and `i32 a = 1` becomes `(define a (= a 1))`
/// - `if (a) { g(); }` becomes `(if a {g[]})`, and loops and blocks are written in the same way
/// - `p.x` and `p.g(1)` become `p.x` and `p.g[1]`, also if `p` is a larger expression
/// - `a[0]` becomes `(at a 0)`, and `p.action(1)` becomes `(call p.action 1)` if `action` is a field
/// - a zero value becomes `i32()`
/// - `point { x = 1 }` becomes `point{(= x 1)}`, also if the name is not written in the source, and `new node(5)` becomes `(new node[5])`
/// - `{ 1, 2 }` becomes `owned i32[]{1 2}`, or `{1 2}` if its type is unknown
/// - `i32[n][4]` becomes `(new owned i32[][4] n 4)`
/// - `++a` becomes `(++ a)`, and `a++` becomes `(a ++)`
/// - `sizeof(a)` becomes `(sizeof i32)`, with the type of `a`
/// - `lengthof(a)` becomes `(lengthof a)`, also for `byte_length` and `substring`, and `a ? b : c` becomes `(? a b c)`
/// - a function that is used as a value becomes its name, without `[]`
/// - a conversion becomes `i64(a)`, also if it is not written in the source
/// - `simd_min(a, b)` becomes `simd_min[a b]`, and `simd_shuffle(a, { 1, 0 })` becomes `simd_shuffle[a @1 0]` with its positions
/// - an enum value becomes `color::red`, with the full path of the enum
/// - a lambda becomes `(lambda (:= a a))`, with every variable that it captures and the value of it in the surrounding code
/// - a node that could not be parsed becomes `<error>`
inline std::string describe_node(const shade::ast_node &node) {
    using shade::ast_node_types;

    if (node.node_state == shade::ast_node_state::compiler_error) {
        return "<error>";
    }

    const std::string value = node.value.to_c_string();
    const auto get_child = [&node](const size_t index) -> const shade::ast_node & { return node.get_child_node(index); };
    const auto get_argument = [&node](const size_t index) -> const shade::ast_node & { return node.get_argument_node(index); };
    const auto children = [&] { return describe_nodes(node.get_child_node_count(), get_child); };
    const auto arguments = [&] { return describe_nodes(node.get_argument_node_count(), get_argument); };
    const auto with_body = [&](const std::string &keyword) {
        return "(" + keyword + (node.get_argument_node_count() == 0 ? "" : " " + arguments()) + " {" + children() + "})";
    };

    switch (node.type) {
        case ast_node_types::conditional: return with_body("if");
        case ast_node_types::conditional_else_if: return with_body("else-if");
        case ast_node_types::conditional_else: return with_body("else");
        case ast_node_types::block: return with_body("block");
        case ast_node_types::loop_for: return with_body("for");
        case ast_node_types::loop_foreach: return with_body("foreach");
        case ast_node_types::loop_while: return with_body("while");
        case ast_node_types::empty: return "<empty>";
        case ast_node_types::unknown: return "<unknown>";
        case ast_node_types::conversion: return describe_type(*node.related_type_expression) + "(" + children() + ")";
        case ast_node_types::zero_value: return describe_type(*node.related_type_expression) + "()";
        case ast_node_types::enum_value: return describe_type_of(node) + "::" + value;
        case ast_node_types::initializer_list: return value + "{" + arguments() + "}";
        case ast_node_types::array_list: return (node.related_type_expression == nullptr ? "" : describe_type_of(node)) + "{" + arguments() + "}";
        case ast_node_types::lambda: return "(lambda" + (node.get_argument_node_count() == 0 ? "" : " " + arguments()) + ")";
        case ast_node_types::increment: return node.is_postfix ? "(" + children() + " " + value + ")" : "(" + value + " " + children() + ")";
        case ast_node_types::length_of_statement: return "(lengthof " + children() + ")";
        case ast_node_types::byte_length: return "(byte_length " + children() + ")";
        case ast_node_types::substring: return "(substring " + children() + ")";
        case ast_node_types::sizeof_statement: return "(sizeof " + (node.measured_type == nullptr ? "<unknown>" : describe_type(*node.measured_type)) + ")";
        case ast_node_types::conditional_expression: return "(? " + arguments() + ")";
        case ast_node_types::array_alloc: return "(new " + describe_type_of(node) + " " + arguments() + ")";
        case ast_node_types::simd_call: {
            std::string positions;

            for (const auto position : node.positions) {
                positions += (positions.empty() ? " @" : " ") + std::to_string(position);
            }

            return value + "[" + children() + (node.get_argument_node_count() == 0 ? "" : " " + arguments()) + positions + "]";
        }
        case ast_node_types::subscript: return "(at " + children() + " " + arguments() + ")";
        case ast_node_types::function_call:
            if (node.is_function_value) {
                return value;
            }
            if (value.empty()) {
                return "(call " + children() + (node.get_argument_node_count() == 0 ? "" : " " + arguments()) + ")";
            }
            return (node.get_child_node_count() == 0 ? "" : children() + ".") + value + "[" + arguments() + "]";
        case ast_node_types::member_access: return children() + "." + value;
        case ast_node_types::variable_definition: return "(define " + value + (node.get_child_node_count() == 0 ? "" : " " + children()) + ")";
        case ast_node_types::constant_value: return node.token->kind == shade::token_kind::string ? "\"" + value + "\"" : value;
        default: break;
    }

    if (node.get_child_node_count() == 0) {
        return value;
    }

    //an operator with a single operand has a left operand of the type unknown.
    const bool has_single_operand = (node.is_unary_operation || node.type == ast_node_types::return_statement || node.type == ast_node_types::exit_statement) && get_child(0).type == ast_node_types::unknown;

    return "(" + value + " " + (has_single_operand ? describe_node(get_child(1)) : children()) + ")";
}

/// Writes all statements in the body of a function, see `describe_node`.
inline std::string describe_function(const shade::function_definition *function) {
    if (function == nullptr) {
        return "<no function>";
    }

    if (function->ast == nullptr) {
        return "<no body>";
    }

    return describe_nodes(function->ast->size(), [function](const size_t index) -> const shade::ast_node & { return function->ast->at(index); });
}

/// Writes all module-level statements of a module, see `describe_node`.
inline std::string describe_module(const shade::module_definition *module) {
    if (module == nullptr) {
        return "<no module>";
    }

    if (module->ast == nullptr) {
        return "<no statements>";
    }

    return describe_nodes(module->ast->size(), [module](const size_t index) -> const shade::ast_node & { return module->ast->at(index); });
}

/// Writes the variables that belong to a module itself, such as `i32 x; private string y;`.
inline std::string describe_variables(const shade::module_definition *module) {
    if (module == nullptr) {
        return "<no module>";
    }

    std::string result;

    for (const auto &variable : module->variables) {
        if (!variable.is_in_block) {
            result += (result.empty() ? "" : " ") + std::string(variable.is_private ? "private " : "") + describe_type(variable.type_declaration) + " " + variable.name.to_c_string() + ";";
        }
    }

    return result;
}

/// Writes the generic parameters, arguments and return type of a function, such as `<T>(T a, i32 b = 5) -> T[]`.
inline std::string describe_signature(const shade::function_definition *function) {
    if (function == nullptr) {
        return "<no function>";
    }

    std::string generics;

    for (const auto &parameter : function->generic_parameters) {
        generics += (generics.empty() ? "" : ", ") + std::string(parameter->name.to_c_string());
    }

    std::string arguments;

    for (const auto &argument : function->arguments) {
        arguments += (arguments.empty() ? "" : ", ") + describe_type(argument.type) + " " + argument.name.to_c_string();

        if (argument.default_value != nullptr) {
            arguments += " = " + describe_node(*argument.default_value);
        }
    }

    return (generics.empty() ? "" : "<" + generics + ">") + "(" + arguments + ")" + (function->has_return_type ? " -> " + describe_type(function->return_type) : "");
}

/// Writes the signature as it is declared in the source: for an instance such as `max<u8>`, that of `max<T>`.
inline std::string describe_declaration(const shade::function_definition *function) {
    return describe_signature(function != nullptr && !function->generic_arguments.empty() ? function->generic_function : function);
}

#endif //SHADE_PARSED_SOURCE_HPP
