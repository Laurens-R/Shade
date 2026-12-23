//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "module_statement.hpp"

#include <algorithm>

#include "../ast/ast_node.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/source_position.hpp"

namespace shade {
    std::vector<module_statement> get_module_statements(const std::vector<module_definition *> &modules) {
        std::vector<module_statement> statements;

        for (auto *const module : modules) {
            if (module->has_errors || module->ast == nullptr) {
                continue;
            }

            for (const auto &node : *module->ast) {
                //a single `;` has no position, and does nothing
                if (node.type != ast_node_types::empty) {
                    statements.push_back({.module = module, .node = &node});
                }
            }
        }

        //any token in a statement will do, because statements never overlap
        std::ranges::stable_sort(statements, {}, [](const module_statement &statement) {
            return source_position{.line = statement.node->token->line, .column = statement.node->token->column};
        });

        return statements;
    }
} // shade
