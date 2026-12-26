//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_MODULE_H
#define SHADE_MODULE_H

#include <cstddef>
#include <deque>
#include <memory>
#include <vector>

#include "../../../shared/utils/cstring.hpp"
#include "../parser/scanning/parsed_ranges.hpp"

#include "function_definition.hpp"
#include "name_table.hpp"
#include "source_position.hpp"
#include "source_range.hpp"
#include "type_definition.hpp"
#include "variable_definition.hpp"

namespace shade {
    struct ast_node;

    struct module_definition {
        private:
            module_definition *p_parent_module = nullptr;
            std::unique_ptr<std::deque<module_definition>> p_child_modules;
            std::deque<type_definition> p_child_types;
            std::deque<function_definition> p_child_functions;
            name_table p_module_names;
            name_table p_type_names;
            name_table p_function_names;
            name_table p_variable_names;

            /// Finds a module by its path from this module on. Returns nullptr if it does not exist.
            module_definition *find_namespace(const cstring &path);

            /// Finds the module that the last name of an absolute path belongs to. Returns nullptr if it does not exist.
            module_definition *find_parent_module(const cstring &path);

            /// Looks up a path as it is written in the source: in this module first, and then in each enclosing module.
            /// A path that starts with `::` is only looked up in the global module.
            /// `find_in_module` receives the module that the path points to and the last name of the path, and returns a pointer.
            template <typename find_function>
            auto find_by_relative_path(const cstring &path, find_function find_in_module);

        public:
            std::shared_ptr<std::vector<ast_node>> ast;
            /// A deque, because AST nodes keep pointers to the types of the variables.
            std::deque<variable_definition> variables;
            std::vector<parsed_ranges> module_statements;

            cstring name;
            cstring full_path;
            parsed_ranges *related_token_capture = nullptr;
            /// The name in the first part of the module. Line 0 for the global module.
            source_position name_position;
            /// One for each part of the module, in the order of the source.
            std::vector<source_range> ranges;
            /// Whether the module can only be used inside the module that contains it.
            bool is_private = false;
            /// Whether an error has been logged for the module itself or its statements. The types, functions and modules in it have their own marks.
            bool has_errors = false;

            module_definition();
            module_definition(const cstring &module_name, const cstring &module_path, module_definition *parent = nullptr);

            /// The child modules, types and functions refer to this module, so it has to stay at the same address.
            module_definition(const module_definition &) = delete;
            module_definition &operator=(const module_definition &) = delete;

            [[nodiscard]] auto begin();
            [[nodiscard]] auto end();
            [[nodiscard]] auto size();

            /// The module that contains this one. Returns nullptr for the global module.
            [[nodiscard]] const module_definition *get_parent_module() const;

            /// Whether this is the other module, or is nested in it at any depth.
            [[nodiscard]] bool is_inside(const module_definition &other) const;

            module_definition *find_namespace_by_absolute_path(const cstring &path);

            module_definition *find_namespace_by_relative_path(const cstring &relative_path);

            type_definition *find_type_by_absolute_path(const cstring &path, size_t generic_parameter_count = 0);

            /// Skips a type with another number of generic parameters, also if it is in a nearer module.
            type_definition *find_type_by_relative_path(const cstring &path, size_t generic_parameter_count = 0);

            /// All types with the name, from the first module that has one. They differ in the number of generic parameters.
            std::vector<type_definition *> find_types_by_relative_path(const cstring &path);

            function_definition *find_function_by_absolute_path(const cstring &path);

            function_definition *find_function_by_relative_path(const cstring &path);

            /// All functions with the name, from the first module that has one. Functions of different modules are never combined. Empty if a struct with the name is nearer.
            std::vector<function_definition *> find_functions_by_relative_path(const cstring &path);

            variable_definition *find_variable_by_absolute_path(const cstring &path);

            /// Returns nullptr if a function or struct with the name is nearer.
            variable_definition *find_variable_by_relative_path(const cstring &path);

            /// Adds a module under its full path, or returns the existing one. Returns nullptr if its parent module does not exist.
            module_definition *add_child_module(const cstring &full_module_path);

            /// Adds a copy of the type to the module in its `module_path`. Returns nullptr if that module does not exist.
            type_definition *add_child_type(const type_definition &type);

            /// Adds a copy of the function to the module in its `parent_path`, or of a method to its `related_type`. Returns nullptr if that does not exist.
            function_definition *add_child_function(const function_definition &func);

            /// Adds a copy of the variable behind the existing ones. Throws if it has no type.
            void add_variable(const variable_definition &variable);

            /// Finds a variable of the module itself, so not one in a block of a module-level statement.
            variable_definition *find_variable(const cstring &name);

            /// Finds a variable in a block of a module-level statement that has not ended yet.
            variable_definition *find_variable_in_block(const cstring &name);

            /// Finds a variable by its name and the position of that name in the declaration. Returns nullptr if that is not the declaration of a known variable.
            variable_definition *find_variable_at(const cstring &name, size_t name_token_index);

            /// Whether the module itself has a variable with this name that is declared before the given position.
            bool has_variable_before(const cstring &name, size_t name_token_index);

            /// Ends a block of a module-level statement: the variables from the given index on are no longer visible.
            void hide_variables_from(size_t variable_index);
    };
} // shade

#endif //SHADE_MODULE_H
