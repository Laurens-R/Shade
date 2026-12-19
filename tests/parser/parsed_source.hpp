//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_PARSED_SOURCE_HPP
#define SHADE_PARSED_SOURCE_HPP

#include <string>
#include <vector>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compilecontext.hpp>
#include <compiler/lexer/lexer.hpp>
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

/// Writes an expression in prefix notation: `a + g(1)` becomes `(+ a g[1])`, and `i32 a = 1` becomes `(define a (= a 1))`.
inline std::string describe_node(const shade::ast_node & node) {
    std::string result = node.value.to_c_string();

    if (node.type == shade::ast_node_types::variable_definition) {
        return "(define " + result + (node.get_child_node_count() == 0 ? "" : " " + describe_node(node.get_child_node(0))) + ")";
    }

    if (node.type == shade::ast_node_types::function_call) {
        result += "[";
        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            result += (index == 0 ? "" : " ") + describe_node(node.get_argument_node(index));
        }
        return result + "]";
    }

    if (node.get_child_node_count() == 0) return result;

    result = "(" + result;
    for (size_t index = 0; index < node.get_child_node_count(); ++index) {
        const auto & child = node.get_child_node(index);
        if (child.type != shade::ast_node_types::unknown) result += " " + describe_node(child);
    }
    return result + ")";
}

#endif //SHADE_PARSED_SOURCE_HPP
