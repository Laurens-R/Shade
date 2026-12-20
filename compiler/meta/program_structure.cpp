//
// Created by laure on 11/09/2026.
//

#include "program_structure.hpp"

#include <array>

#include "../compiler_exception.hpp"

namespace shade {
    namespace {
        constexpr std::array built_in_types = {
            primitive_types::boolean,
            primitive_types::u8,
            primitive_types::u16,
            primitive_types::u32,
            primitive_types::u64,
            primitive_types::i8,
            primitive_types::i16,
            primitive_types::i32,
            primitive_types::i64,
            primitive_types::f32,
            primitive_types::f64,
            primitive_types::string
        };

        /// Looks up a path with a method of the given module. Returns nullptr if there is no module.
        template <typename definition>
        definition *find_from_module(module_definition *start_module, definition *(module_definition::*find_by_relative_path)(const cstring &), const cstring &relative_path) {
            return start_module == nullptr ? nullptr : (start_module->*find_by_relative_path)(relative_path);
        }
    }

    program_structure::program_structure() {
        p_global_module.full_path = cstring::empty();
        p_global_module.name = cstring::empty();

        for (const auto built_in_type : built_in_types) {
            add_type_definition(type_definition::get_for_primitive_type(built_in_type));
        }
    }

    std::span<type_definition *> program_structure::get_types() {
        return p_registered_types;
    }

    std::span<function_definition *> program_structure::get_functions() {
        return p_registered_functions;
    }

    std::span<module_definition *> program_structure::get_modules() {
        return p_registered_modules;
    }

    module_definition *program_structure::add_module_definition(const cstring &name) {
        const auto full_path = path_utils::remove_global_prefix(name);

        if (contains_module_definition(full_path)) {
            throw compiler_exception("Module already defined.");
        }

        auto *const added_module = p_global_module.add_child_module(full_path);

        if (added_module == nullptr) {
            return nullptr;
        }

        p_registered_modules.push_back(added_module);
        p_registered_module_mapping[full_path.to_c_string()] = p_registered_modules.size() - 1;

        return added_module;
    }

    function_definition *program_structure::add_function_to_module(const cstring &module_path, const function_definition &func) {
        const auto *const found_module = p_global_module.find_namespace_by_absolute_path(module_path);

        if (found_module == nullptr) {
            return nullptr;
        }

        //the given module decides where the function ends up. A method stays with its type.
        auto located_function = func;

        if (!located_function.is_method) {
            located_function.parent_path = found_module->full_path;
        }

        return register_function(p_global_module.add_child_function(located_function));
    }

    function_definition *program_structure::add_function_to_type(const cstring &type_path, const function_definition &func) {
        if (type_path.is_empty()) {
            return nullptr;
        }

        auto *const found_type = get_type_definition(type_path);

        if (found_type == nullptr) {
            return nullptr;
        }

        return register_function(found_type->add_method(func));
    }

    function_definition *program_structure::register_function(function_definition *added_function) {
        if (added_function == nullptr) {
            return nullptr;
        }

        p_registered_functions.push_back(added_function);
        p_registered_function_mapping[added_function->full_path.to_c_string()].push_back(added_function);

        return added_function;
    }

    type_definition *program_structure::add_type_definition(const type_definition &type) {
        const auto full_path = path_utils::remove_global_prefix(type.full_path);

        if (full_path.is_empty()) {
            throw compiler_exception("A type must have a full path.");
        }

        if (contains_type_definition(full_path)) {
            throw compiler_exception("Type already defined.");
        }

        auto located_type = type;
        located_type.name = path_utils::get_object_from_path(full_path);
        located_type.module_path = path_utils::get_parent_namespace_from_path(full_path);

        auto *const added_child = p_global_module.add_child_type(located_type);

        if (added_child == nullptr) {
            return nullptr;
        }

        p_registered_types.push_back(added_child);
        p_registered_type_mapping[full_path.to_c_string()] = p_registered_types.size() - 1;

        for (auto &method : added_child->methods) {
            register_function(&method);
        }

        return added_child;
    }

    type_definition *program_structure::add_instance(const type_definition &instance) {
        auto *const added_instance = add_type_definition(instance);

        if (added_instance == nullptr) {
            throw compiler_exception("add_instance: the module of the generic struct does not exist.");
        }

        p_instance_queue.without_fields.push_back(added_instance);
        p_instance_queue.without_methods.push_back(added_instance);

        return added_instance;
    }

    instance_queue &program_structure::get_instance_queue() {
        return p_instance_queue;
    }

    bool program_structure::contains_type_definition(const cstring &type_path) const {
        return p_registered_type_mapping.contains(type_path.to_c_string());
    }

    bool program_structure::contains_function_definition(const cstring &function_path) const {
        return p_registered_function_mapping.contains(function_path.to_c_string());
    }

    bool program_structure::contains_module_definition(const cstring &module_path) const {
        //the global module always exists, and its path is empty
        return module_path.is_empty() || p_registered_module_mapping.contains(module_path.to_c_string());
    }

    function_definition *program_structure::find_function_definition(const cstring &relative_path, const cstring &module_start_path) {
        return find_from_module(get_module_definition(module_start_path), &module_definition::find_function_by_relative_path, relative_path);
    }

    type_definition *program_structure::find_type_definition(const cstring &relative_path, const cstring &module_start_path) {
        return find_from_module(get_module_definition(module_start_path), &module_definition::find_type_by_relative_path, relative_path);
    }

    type_definition *program_structure::get_type_definition(const cstring &type_path) const {
        if (!contains_type_definition(type_path)) {
            return nullptr;
        }
        return p_registered_types[p_registered_type_mapping.at(type_path.to_c_string())];
    }

    function_definition *program_structure::get_function_definition(const cstring &function_path) const {
        const auto functions = get_function_definitions(function_path);
        return functions.empty() ? nullptr : functions.front();
    }

    std::span<function_definition *const> program_structure::get_function_definitions(const cstring &function_path) const {
        const auto found_functions = p_registered_function_mapping.find(function_path.to_c_string());

        if (found_functions == p_registered_function_mapping.end()) {
            return {};
        }

        return found_functions->second;
    }

    module_definition *program_structure::get_module_definition(const cstring &module_path) {
        if (module_path.is_empty()) {
            return &p_global_module;
        }

        if (!p_registered_module_mapping.contains(module_path.to_c_string())) {
            return nullptr;
        }

        return p_registered_modules[p_registered_module_mapping.at(module_path.to_c_string())];
    }

    module_definition *program_structure::get_global_module() {
        return &p_global_module;
    }
} // shade
