//
// Created by laure on 11/09/2026.
//

#include "program_structure.hpp"
#include "../exceptions.hpp"

namespace shade {
    program_structure::program_structure() {
        _global_module.full_path = cstring::empty();
        _global_module.name      = cstring::empty();

        //prepopulate the type index with built-in primitive types.
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::boolean));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::u8));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::u16));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::u32));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::u64));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::i8));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::i16));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::i32));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::i64));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::f32));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::f64));
        add_type_definition(type_definition::get_for_primitive_type(primitive_types::string));
    }

    std::span<type_definition *> program_structure::get_types() {
        return _registered_types;
    }

    std::span<function_definition *> program_structure::get_functions() {
        return _registered_functions;
    }

    std::span<module_definition *> program_structure::get_modules() {
        return _registered_modules;
    }

    module_definition *program_structure::add_module_definition(const cstring &name) {
        const auto full_path = path_utils::remove_global_prefix(name);
        if (contains_module_definition(full_path)) {
            throw compiler_exception("Module already defined.");
        }

        auto added_module = _global_module.add_child_module(full_path);
        if (added_module == nullptr) return nullptr;

        _registered_modules.push_back(added_module);
        _registered_module_mapping[full_path.to_c_string()] = _registered_modules.size() - 1;

        return added_module;
    }

    function_definition *program_structure::add_function_to_module(const cstring &module_path, const function_definition &func) {
        const auto * const found_module = _global_module.find_namespace_by_absolute_path(module_path);
        if (found_module == nullptr) return nullptr;

        //the given module decides where the function ends up. A method stays with its type.
        auto located_function = func;
        if (!located_function.is_method) located_function.parent_path = found_module->full_path;

        return register_function(_global_module.add_child_function(located_function));
    }

    function_definition *program_structure::add_function_to_type(const cstring &type_path, const function_definition &func) {
        if (type_path.is_empty()) return nullptr;

        auto found_type = get_type_definition(type_path);
        if (found_type == nullptr) return nullptr;

        return register_function(found_type->add_method(func));
    }

    function_definition *program_structure::register_function(function_definition *added_function) {
        if (added_function == nullptr) return nullptr;

        _registered_functions.push_back(added_function);
        _registered_function_mapping[added_function->full_path.to_c_string()].push_back(added_function);
        return added_function;
    }

    type_definition *program_structure::add_type_definition(const type_definition &typeinfo) {
        const auto full_path = path_utils::remove_global_prefix(typeinfo.full_path);
        if (full_path.is_empty()) {
            throw compiler_exception("A type must have a full path.");
        }

        if (contains_type_definition(full_path)) {
            throw compiler_exception("Type already defined.");
        }

        auto located_type = typeinfo;
        located_type.name = path_utils::get_object_from_path(full_path);
        located_type.module_path = path_utils::get_parent_namespace_from_path(full_path);

        auto added_child = _global_module.add_child_type(located_type);
        if (added_child == nullptr) return nullptr;

        _registered_types.push_back(added_child);
        _registered_type_mapping[full_path.to_c_string()] = _registered_types.size() - 1;

        for (auto &method : added_child->methods) register_function(&method);

        return added_child;
    }

    type_definition *program_structure::add_instance(const type_definition &instance) {
        auto * const added_instance = add_type_definition(instance);
        if (added_instance == nullptr) {
            throw compiler_exception("add_instance: the module of the generic struct does not exist.");
        }

        _instance_queue.without_fields.push_back(added_instance);
        _instance_queue.without_methods.push_back(added_instance);
        return added_instance;
    }

    instance_queue &program_structure::get_instance_queue() {
        return _instance_queue;
    }

    bool program_structure::contains_type_definition(const cstring &type_path) {
        return _registered_type_mapping.contains(type_path.to_c_string());
    }

    bool program_structure::contains_function_definition(const cstring &function_path) {
        return _registered_function_mapping.contains(function_path.to_c_string());
    }

    bool program_structure::contains_module_definition(const cstring &module_path) {
        //the global module always exists, and its path is empty
        return module_path.is_empty() || _registered_module_mapping.contains(module_path.to_c_string());
    }

    function_definition * program_structure::find_function_definition(const cstring &relative_path, const cstring &module_start_path) {
        module_definition * mod_def = get_module_definition(module_start_path);

        if (mod_def == nullptr) return nullptr;

        return mod_def->find_function_by_relative_path(relative_path);
    }

    type_definition * program_structure::find_type_definition(const cstring &relative_path, const cstring &module_start_path) {
        module_definition * mod_def = get_module_definition(module_start_path);

        if (mod_def == nullptr) return nullptr;

        return mod_def->find_type_by_relative_path(relative_path);
    }

    type_definition * program_structure::get_type_definition(const cstring &type_path) {
        if (!contains_type_definition(type_path)) return nullptr;
        return _registered_types[_registered_type_mapping.at(type_path.to_c_string())];
    }

    function_definition * program_structure::get_function_definition(const cstring &function_path) {
        const auto functions = get_function_definitions(function_path);
        return functions.empty() ? nullptr : functions.front();
    }

    std::span<function_definition * const> program_structure::get_function_definitions(const cstring &function_path) const {
        const auto found_functions = _registered_function_mapping.find(function_path.to_c_string());
        if (found_functions == _registered_function_mapping.end()) return {};
        return found_functions->second;
    }

    module_definition * program_structure::get_module_definition(const cstring &module_path) {
        if (module_path.is_empty()) return &_global_module;
        if (!_registered_module_mapping.contains(module_path.to_c_string())) return nullptr;
        return _registered_modules[_registered_module_mapping.at(module_path.to_c_string())];
    }

    module_definition * program_structure::get_global_module() {
        return &_global_module;
    }
}
