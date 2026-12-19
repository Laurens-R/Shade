//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_FUNCTION_H
#define SHADE_FUNCTION_H

#include <deque>
#include <memory>
#include <vector>

#include "../../shared/utils/cstring.hpp"

#include "attribute.hpp"
#include "type_expression.hpp"
#include "variable_definition.hpp"

namespace shade
{
    struct type_definition;

    struct ast_node;

    struct function_argument
    {
        cstring name;
        type_expression type;
        /// The value if the argument is left out of a call. Empty if it is required.
        std::shared_ptr<ast_node> default_value;
    };

    struct module_definition;
    struct parsed_ranges;

    struct function_definition final
    {
        /// The placeholders for the generic parameters of the function itself, without those of its struct.
        std::vector<std::shared_ptr<type_definition>> generic_parameters;
        std::vector<function_argument> arguments;
        std::vector<attribute> attributes;
        /// A deque, because AST nodes keep pointers to the types of the variables.
        std::deque<variable_definition> variables;
        cstring name;
        cstring full_path;
        cstring parent_path;

        std::shared_ptr<std::vector<ast_node>> ast;
        module_definition* related_module = nullptr;
        parsed_ranges * related_token_capture = nullptr;
        type_definition* related_type = nullptr;
        type_expression return_type{};

        bool has_return_type = false;
        bool is_method = false;

        static function_definition create(const cstring &full_path, bool is_method);

        void add_variable(variable_definition &var);

        /// Finds a variable that is visible at this point in the function.
        variable_definition *find_variable(const cstring &name);
        function_argument *find_argument(const cstring &name);

        /// Ends a block: the variables from the given index on are no longer visible.
        void hide_variables_from(size_t variable_index);

    };

#define SHADE_FUNCTION_DEFINITION_DEFINED 1
} // shade

#endif //SHADE_FUNCTION_H
