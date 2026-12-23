//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MODULE_STATEMENT_HPP
#define SHADE_MODULE_STATEMENT_HPP

#include <vector>

namespace shade {
    struct ast_node;
    struct module_definition;

    struct module_statement {
        module_definition *module;
        const ast_node *node;
    };

    /// The module-level statements of all modules together, in the order of the source. Without those of a module with errors.
    std::vector<module_statement> get_module_statements(const std::vector<module_definition *> &modules);
} // shade

#endif //SHADE_MODULE_STATEMENT_HPP
