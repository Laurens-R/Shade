//
// Created by laure on 11/09/2026.
//

#include "program_structure.hpp"

#include <algorithm>
#include <array>

#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"

#include "simd_elements.hpp"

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
            primitive_types::character,
            primitive_types::string
        };
    }

    program_structure::program_structure() {
        p_global_module.full_path = cstring::empty();
        p_global_module.name = cstring::empty();

        for (const auto built_in_type : built_in_types) {
            add_type_definition(type_definition::get_for_primitive_type(built_in_type));
        }

        add_simd_types();
    }

    void program_structure::add_simd_types() {
        for (const auto name : {spelling::types::simd_128, spelling::types::simd_256}) {
            const auto *const generic_type = add_type_definition(type_definition::create_generic_simd_type(name));

            //they have no fields and methods, so the queue for instances does not have to complete them
            for (const auto element : simd_elements::all) {
                auto *const element_type = get_type_definition(type_definition::get_for_primitive_type(element).name);
                add_type_definition(generic_type->create_instance({{.type = element_type}}));
            }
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

    function_definition *program_structure::add_function_to_type(type_definition &type, const function_definition &func) {
        const bool is_registered = std::ranges::contains(get_type_definitions(type.full_path), &type);

        return is_registered ? register_function(type.add_method(func)) : nullptr;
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

        if (get_type_definition(full_path, type.generic_parameter_count) != nullptr) {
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
        p_registered_type_mapping[full_path.to_c_string()].push_back(added_child);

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
        return p_registered_type_mapping.contains(type_path.to_std_string_view());
    }

    bool program_structure::contains_function_definition(const cstring &function_path) const {
        return p_registered_function_mapping.contains(function_path.to_std_string_view());
    }

    bool program_structure::contains_module_definition(const cstring &module_path) const {
        //the global module always exists, and its path is empty
        return module_path.is_empty() || p_registered_module_mapping.contains(module_path.to_std_string_view());
    }

    function_definition *program_structure::find_function_definition(const cstring &relative_path, const cstring &module_start_path) {
        auto *const start_module = get_module_definition(module_start_path);
        return start_module == nullptr ? nullptr : start_module->find_function_by_relative_path(relative_path);
    }

    type_definition *program_structure::find_type_definition(const cstring &relative_path, const cstring &module_start_path, const size_t generic_parameter_count) {
        auto *const start_module = get_module_definition(module_start_path);
        return start_module == nullptr ? nullptr : start_module->find_type_by_relative_path(relative_path, generic_parameter_count);
    }

    std::vector<type_definition *> program_structure::find_type_definitions(const cstring &relative_path, const cstring &module_start_path) {
        auto *const start_module = get_module_definition(module_start_path);
        return start_module == nullptr ? std::vector<type_definition *>{} : start_module->find_types_by_relative_path(relative_path);
    }

    type_definition *program_structure::get_type_definition(const cstring &type_path, const size_t generic_parameter_count) const {
        const auto types = get_type_definitions(type_path);
        const auto found_type = std::ranges::find(types, generic_parameter_count, &type_definition::generic_parameter_count);

        return found_type == types.end() ? nullptr : *found_type;
    }

    std::span<type_definition *const> program_structure::get_type_definitions(const cstring &type_path) const {
        const auto found_types = p_registered_type_mapping.find(type_path.to_std_string_view());

        if (found_types == p_registered_type_mapping.end()) {
            return {};
        }

        return found_types->second;
    }

    function_definition *program_structure::get_function_definition(const cstring &function_path) const {
        const auto functions = get_function_definitions(function_path);
        return functions.empty() ? nullptr : functions.front();
    }

    std::span<function_definition *const> program_structure::get_function_definitions(const cstring &function_path) const {
        const auto found_functions = p_registered_function_mapping.find(function_path.to_std_string_view());

        if (found_functions == p_registered_function_mapping.end()) {
            return {};
        }

        return found_functions->second;
    }

    module_definition *program_structure::get_module_definition(const cstring &module_path) {
        if (module_path.is_empty()) {
            return &p_global_module;
        }

        const auto found_module = p_registered_module_mapping.find(module_path.to_std_string_view());

        return found_module == p_registered_module_mapping.end() ? nullptr : p_registered_modules[found_module->second];
    }

    module_definition *program_structure::get_global_module() {
        return &p_global_module;
    }
} // shade
