//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_TYPE_INDEX_H
#define SHADE_TYPE_INDEX_H

#include <cstddef>
#include <span>
#include <vector>

#include "../../../shared/utils/cstring.hpp"
#include "../../../shared/utils/text_hash.hpp"
#include "../lang/path_utils.hpp"

#include "function_definition.hpp"
#include "instance_queue.hpp"
#include "module_definition.hpp"
#include "type_definition.hpp"

namespace shade {
    class program_structure {
        private:
            std::vector<type_definition *> p_registered_types;
            std::vector<function_definition *> p_registered_functions;
            std::vector<module_definition *> p_registered_modules;
            /// Structs can have the same path if they have a different number of generic parameters.
            text_map<std::vector<type_definition *>> p_registered_type_mapping;
            /// Functions can have the same path if their parameter types differ.
            text_map<std::vector<function_definition *>> p_registered_function_mapping;
            text_map<size_t> p_registered_module_mapping;

            module_definition p_global_module;
            instance_queue p_instance_queue;

            /// Adds the generic SIMD types and all their instances.
            void add_simd_types();

            /// Makes a function that has been added to a module or type available under its full path. Accepts nullptr, and then returns it.
            function_definition *register_function(function_definition *added_function);

        public:
            program_structure();

            /// Returns all the currently known types.
            std::span<type_definition *> get_types();

            /// Returns all the currently known functions.
            std::span<function_definition *> get_functions();

            /// Returns all the currently known modules.
            std::span<module_definition *> get_modules();

            /// Adds a copy of the function to the module with the given complete path, such as `std::io`. A method is added to its type instead.
            /// Returns a pointer to the added function definition, or nullptr if the module does not exist.
            function_definition *add_function_to_module(const cstring &module_path, const function_definition &func);

            /// Adds a copy of the function to the type (a struct). Several structs can have the same path, so the path is not enough to find it.
            /// Returns a pointer to the added function definition, or nullptr if the type is not part of the program structure.
            function_definition *add_function_to_type(type_definition &type, const function_definition &func);

            /// Adds a module to the program structure. Its name is a complete path, such as `std::io`. Throws if the module already exists.
            /// Returns a pointer to the added module definition, or nullptr if its parent module does not exist.
            module_definition *add_module_definition(const cstring &name);

            /// Adds a copy of the type to the program structure, including its methods. Throws if there is already a type with the same path and the same number of generic parameters.
            /// Ensure that its `full_path` is correct, because it determines the location of the type in the program structure.
            /// Returns a pointer to the added type definition, or nullptr if the module in its path does not exist.
            type_definition *add_type_definition(const type_definition &type);

            /// Adds an instance of a generic struct without contents, see `type_definition::create_instance`, and puts it in the queue to get its contents.
            /// Throws if it already exists. Returns a pointer to the added instance.
            type_definition *add_instance(const type_definition &instance);

            /// Returns the work that still has to be done for the instances of generic structs.
            instance_queue &get_instance_queue();

            /// Whether there is a type at the specified path, such as `std::io::file`, with any number of generic parameters.
            bool contains_type_definition(const cstring &type_path) const;

            /// Whether there is a function at the specified path, such as `std::io::file::read`. It can be inside a module or a type.
            bool contains_function_definition(const cstring &function_path) const;

            /// Whether there is a module at the specified path, such as `std::io`.
            bool contains_module_definition(const cstring &module_path) const;

            /// Finds a function by its path as stated in the code, such as `console::read`, from the module where it is being requested, such as `std::io`.
            /// Returns nullptr if it does not exist.
            function_definition *find_function_definition(const cstring &relative_path, const cstring &module_start_path);

            /// Finds a type by its path as stated in the code, such as `string_builder`, from the module where it is being requested, such as `std::io`.
            /// A type with another number of generic parameters is skipped. Returns nullptr if it does not exist.
            type_definition *find_type_definition(const cstring &relative_path, const cstring &module_start_path, size_t generic_parameter_count = 0);

            /// Finds all types with a path as stated in the code, from the nearest module that has one. They differ in the number of generic parameters. Empty if there are none.
            std::vector<type_definition *> find_type_definitions(const cstring &relative_path, const cstring &module_start_path);

            /// Gets the type at the specified path, such as `string_builder`, with this number of generic parameters. Returns nullptr if it does not exist.
            type_definition *get_type_definition(const cstring &type_path, size_t generic_parameter_count = 0) const;

            /// Gets all types at the specified path, such as `m::result`, in the order in which they were added. Empty if there are none.
            std::span<type_definition *const> get_type_definitions(const cstring &type_path) const;

            /// Gets the first function that was added at the specified path, such as `std::io::print`. Returns nullptr if there is none.
            function_definition *get_function_definition(const cstring &function_path) const;

            /// Gets all functions at the specified path, such as `std::io::print`, in the order in which they were added. Empty if there are none.
            std::span<function_definition *const> get_function_definitions(const cstring &function_path) const;

            /// Gets the module at the specified path, such as `std::io`. Returns nullptr if it does not exist.
            module_definition *get_module_definition(const cstring &module_path);

            /// Gets the global module.
            module_definition *get_global_module();
    };
} // shade

#endif //SHADE_TYPE_INDEX_H
