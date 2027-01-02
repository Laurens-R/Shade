//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_PRESERVED_DEFINITIONS_HPP
#define SHADE_PRESERVED_DEFINITIONS_HPP

#include <unordered_set>
#include <variant>
#include <vector>

namespace shade {
    struct ast_node;
    struct function_definition;
    struct type_definition;
    struct type_expression;
    class program_structure;

    /// The functions and structs with `@preserve`, and everything that they use at any depth. See /docs/compiler/code-generation/code-organisation.md#preserved-definitions.
    class preserved_definitions {
        private:
            std::unordered_set<const function_definition *> p_functions;
            std::unordered_set<const type_definition *> p_structs;
            /// What has been added, but of which the contents have not been looked at.
            std::vector<std::variant<const function_definition *, const type_definition *>> p_unvisited_definitions;

            void add_function(const function_definition &function);
            void add_struct(const type_definition &type);
            /// The struct itself, or that of the elements or of what the type refers to. A function type has none.
            void add_struct_of(const type_expression &type);

            void visit(const function_definition &function);
            void visit(const type_definition &type);
            /// Also visits every node in this one.
            void visit(const ast_node &node);

        public:
            /// The bodies of all functions must be complete.
            explicit preserved_definitions(program_structure &structure);

            [[nodiscard]] bool contains(const function_definition &function) const;
            [[nodiscard]] bool contains(const type_definition &type) const;
    };
} // shade

#endif //SHADE_PRESERVED_DEFINITIONS_HPP
