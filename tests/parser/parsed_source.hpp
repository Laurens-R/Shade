//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_PARSED_SOURCE_HPP
#define SHADE_PARSED_SOURCE_HPP

#include <cstddef>
#include <string>
#include <vector>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compilecontext.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/lexer/token_kind.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/parser/parser.hpp>

/// Source code that has been through both passes of the parser, together with everything the results refer to.
struct parsed_source {
    shade::compile_context context;
    std::vector<shade::language_token> tokens;
    shade::parser parser;

    explicit parsed_source(const shade::cstring & source)
        : tokens(shade::lexer(source, context).tokenize()), parser(context, tokens) {
        parser.first_mapping_pass();
        parser.second_parsing_pass();
    }

    parsed_source(const parsed_source &) = delete;
    parsed_source & operator=(const parsed_source &) = delete;

    shade::function_definition * get_function(const char * path) {
        return context.get_program_structure().get_function_definition(path);
    }

    /// All error messages with their position, to show when a test fails.
    std::string describe_errors() const {
        std::string result;
        for (const auto & error : context.get_errors()) {
            result += std::to_string(error.line) + ":" + std::to_string(error.column) + " " + error.message.to_c_string() + "\n";
        }
        return result;
    }

    /// Whether there is at least one error, and all of them have a position.
    bool has_only_errors_with_position() const {
        for (const auto & error : context.get_errors()) {
            if (error.line == 0 || error.column == 0) return false;
        }
        return !context.get_errors().empty();
    }
};

inline std::string describe_node(const shade::ast_node & node);

/// Writes a number of nodes, separated by spaces. `get_node` gives the node at an index.
std::string describe_nodes(const size_t node_count, const auto & get_node) {
    std::string result;
    for (size_t index = 0; index < node_count; ++index) {
        result += (index == 0 ? "" : " ") + describe_node(get_node(index));
    }
    return result;
}

/// Writes a node in prefix notation, together with everything in it:
/// - `a + g(1)` becomes `(+ a g[1])`, and `i32 a = 1` becomes `(define a (= a 1))`
/// - `if (a) { g(); }` becomes `(if a {g[]})`, and loops are written in the same way
/// - a node that could not be parsed becomes `<error>`
inline std::string describe_node(const shade::ast_node & node) {
    using shade::ast_node_types;

    if (node.node_state == shade::ast_node_state::compiler_error) return "<error>";

    const std::string value = node.value.to_c_string();
    const auto get_child = [&node](const size_t index) -> const shade::ast_node & { return node.get_child_node(index); };
    const auto get_argument = [&node](const size_t index) -> const shade::ast_node & { return node.get_argument_node(index); };
    const auto children = [&] { return describe_nodes(node.get_child_node_count(), get_child); };
    const auto arguments = [&] { return describe_nodes(node.get_argument_node_count(), get_argument); };
    const auto with_body = [&](const std::string & keyword) {
        return "(" + keyword + (node.get_argument_node_count() == 0 ? "" : " " + arguments()) + " {" + children() + "})";
    };

    switch (node.type) {
        case ast_node_types::conditional: return with_body("if");
        case ast_node_types::conditional_else_if: return with_body("else-if");
        case ast_node_types::conditional_else: return with_body("else");
        case ast_node_types::loop_for: return with_body("for");
        case ast_node_types::loop_while: return with_body("while");
        case ast_node_types::empty: return "<empty>";
        case ast_node_types::unknown: return "<unknown>";
        case ast_node_types::function_call: return value + "[" + arguments() + "]";
        case ast_node_types::variable_definition: return "(define " + value + (node.get_child_node_count() == 0 ? "" : " " + children()) + ")";
        case ast_node_types::constant_value: return node.token->kind == shade::token_kind::string ? "\"" + value + "\"" : value;
        default: break;
    }

    if (node.get_child_node_count() == 0) return value;

    //an operator with a single operand has a left operand of the type unknown.
    const bool has_single_operand = (node.is_unary_operation || node.type == ast_node_types::return_statement) && get_child(0).type == ast_node_types::unknown;
    return "(" + value + " " + (has_single_operand ? describe_node(get_child(1)) : children()) + ")";
}

/// Writes all statements in the body of a function, see `describe_node`.
inline std::string describe_function(const shade::function_definition * function) {
    if (function == nullptr) return "<no function>";
    if (function->ast == nullptr) return "<no body>";
    return describe_nodes(function->ast->size(), [function](const size_t index) -> const shade::ast_node & { return function->ast->at(index); });
}

#endif //SHADE_PARSED_SOURCE_HPP
