//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_AST_NODE_H
#define SHADE_AST_NODE_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "../../../shared/utils/cstring.hpp"
#include "../lexer/language_token.hpp"
#include "../meta/simd_function.hpp"

#include "variable_identity.hpp"

namespace shade {
    struct type_definition;
    struct type_expression;
    struct function_definition;

    enum class ast_node_types {
        alloc,
        array_alloc,
        array_list,
        assignment,
        begin_precedence,
        binary_logic,
        block,
        break_statement,
        byte_length,
        conditional,
        conditional_else_if,
        conditional_else,
        conditional_expression,
        constant_reference,
        constant_value,
        continue_statement,
        conversion,
        empty,
        end_precedence,
        enum_value,
        exit_statement,
        extern_c_function_call,
        extern_function_call,
        free_statement,
        function_call,
        function_definition,
        increment,
        initializer_list,
        lambda,
        length_of_statement,
        loop_for,
        loop_foreach,
        loop_while,
        member_access,
        module_definition,
        move,
        null_value,
        operation,
        return_statement,
        simd_call,
        sizeof_statement,
        subscript,
        substring,
        structure_definition,
        this_reference,
        unknown,
        variable_definition,
        variable_reference,
        zero_value,
    };

    enum class ast_node_state {
        ok,
        compiler_error,
        compiler_warning
    };

    struct ast_node {
        private:
            std::shared_ptr<std::vector<ast_node>> p_children;
            std::shared_ptr<std::vector<ast_node>> p_argument_nodes;

            /// Stores the left node at index 0, or the right node at index 1. Makes this a binary node first if it does not have two children.
            void set_binary_node(size_t index, ast_node node);

            /// The left node at index 0, or the right node at index 1. `nullptr` if this is not a binary node.
            ast_node *get_binary_node(size_t index);

        public:
            ast_node *parent = nullptr;
            ast_node_types type = ast_node_types::unknown;
            const language_token *token = nullptr;
            type_definition *related_type = nullptr;
            type_expression *related_type_expression = nullptr;
            /// Only set if `related_type_expression` is not stored in a definition, such as the type of an element.
            std::shared_ptr<type_expression> owned_type_expression;
            /// Only for a `sizeof_statement`: the type of which the size is asked. Empty if it is only known after monomorphizing.
            std::shared_ptr<type_expression> measured_type;
            /// Only for a `variable_reference` to a constant: the node of its initial value, shared with `variable_expression` of the variable.
            std::shared_ptr<const ast_node> constant_value;
            /// Only for a `+` that joins constants: the number of bytes of the text. It is stored, because constants that each use the one before them twice would take too long to calculate again.
            std::optional<size_t> text_length;
            /// Only for an integer calculation with a value that is known: the bits of that value in its own type. It is stored for the same reason.
            std::optional<uint64_t> integer_bits;
            /// Only for a `simd_call` of `simd_shuffle`: the position of each element of the result. Empty if they are only known after monomorphizing, and the list is then an argument node.
            std::vector<uint8_t> positions;
            /// Only for a `simd_call`.
            simd_function called_simd_function = simd_function::none;
            function_definition *related_function_definition = nullptr;
            cstring value;
            /// Only for a `variable_reference`, `variable_definition` or `member_access`.
            variable_identity variable;
            bool is_unary_operation = false;
            /// For a `function_call`: the function itself is the value, as in `apply(twice, 5)`, so it is not called.
            bool is_function_value = false;
            bool is_binary_node = false;
            /// For a `variable_reference` with a `constant_value`: that value is only known when the generic arguments are.
            bool depends_on_generic = false;
            /// For an `increment`: the operator comes after the operand, so the value of the node is the old one.
            bool is_postfix = false;
            ast_node_state node_state = ast_node_state::ok;

            /// A copy that shares no child or argument nodes with this node, so that changing the copy does not change this node.
            [[nodiscard]] ast_node create_deep_copy() const;

            /// Gives the node a type of its own, which is not stored in a definition.
            void set_type(const type_expression &type);

            bool has_arguments() const;

            bool has_child_nodes() const;

            void ensure_child_nodes();

            void ensure_argument_nodes();

            /// Like the other functions that add a node: move a node that is no longer needed, so that nothing is copied.
            void set_left_node(ast_node node);

            void set_right_node(ast_node node);

            ast_node *get_left_node();

            ast_node *get_right_node();

            void append_child_nodes(std::vector<ast_node> nodes);

            void add_child_node(ast_node node);

            [[nodiscard]] ast_node &get_child_node(size_t index) const;

            [[nodiscard]] size_t get_child_node_count() const;

            void add_argument_node(ast_node node);

            [[nodiscard]] ast_node &get_argument_node(size_t index) const;

            [[nodiscard]] size_t get_argument_node_count() const;
    };
} // shade

#endif //SHADE_AST_NODE_H
