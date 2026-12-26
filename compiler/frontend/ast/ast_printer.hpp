//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_AST_PRINTER_HPP
#define SHADE_AST_PRINTER_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace shade {
    struct ast_node;
    struct function_definition;
    struct module_definition;
    struct type_definition;
    class compile_context;
    class source_table;

    /// Writes the program structure with all AST nodes as text, for tests and for finding errors. The code can have errors. See /docs/compiler/parser/ast.md#ast-as-text.
    class ast_printer {
        private:
            const source_table &p_sources;
            std::string p_text;

            explicit ast_printer(const source_table &sources);

            void add_line(size_t depth, std::string_view line);

            /// Adds the node with everything in it. The label comes in front of the node.
            void add_node(const ast_node &node, size_t depth, std::string_view label = "");

            void add_files();
            void add_module(const module_definition &module);
            void add_type(const type_definition &type);
            void add_function(const function_definition &function);

            /// Everything that is written about the node itself.
            [[nodiscard]] std::string describe(const ast_node &node) const;

        public:
            /// The tokens of the parser must still exist.
            static std::string print(compile_context &context);
    };
} // shade

#endif //SHADE_AST_PRINTER_HPP
