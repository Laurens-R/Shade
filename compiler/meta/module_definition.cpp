//
// Created by laure on 11/09/2026.
//

#include "module_definition.hpp"

#include "../lang/path_utils.hpp"
#include "../lang/spelling.hpp"

namespace shade {
    module_definition::module_definition()
        : p_child_modules{std::make_unique<std::deque<module_definition>>()} {}

    module_definition::module_definition(const cstring &module_name, const cstring &module_path, module_definition *parent)
        : p_parent_module{parent}, p_child_modules{std::make_unique<std::deque<module_definition>>()}, name(module_name), full_path{module_path} {}

    auto module_definition::begin() {
        return p_child_modules->begin();
    }

    auto module_definition::end() {
        return p_child_modules->end();
    }

    auto module_definition::size() {
        return p_child_modules->size();
    }

    const module_definition *module_definition::get_parent_module() const {
        return p_parent_module;
    }

    bool module_definition::is_inside(const module_definition &other) const {
        return this == &other || (p_parent_module != nullptr && p_parent_module->is_inside(other));
    }

    module_definition *module_definition::find_namespace_by_absolute_path(const cstring &path) {
        if (p_parent_module != nullptr) {
            return p_parent_module->module_definition::find_namespace_by_absolute_path(path);
        }

        if (path == full_path) {
            return this;
        }

        //the global module has no path, but any other module can be a root as well
        const cstring root_prefix = full_path + spelling::modules::module_separator;

        if (!full_path.is_empty() && path.begins_with(root_prefix)) {
            return find_namespace(path.substring(root_prefix.length(), path.length()));
        }

        return find_namespace(path);
    }

    module_definition *module_definition::find_namespace(const cstring &path) {
        if (path.is_empty()) {
            return this;
        }

        module_definition *current_module = this;

        for (const auto &module_name : path_utils::split(path.to_std_string_view())) {
            auto *const found_child = current_module->p_module_names.find(*current_module->p_child_modules, cstring(module_name));

            if (found_child == nullptr) {
                return nullptr;
            }

            current_module = found_child;
        }

        return current_module;
    }

    module_definition *module_definition::find_parent_module(const cstring &path) {
        return find_namespace_by_absolute_path(path_utils::get_parent_namespace_from_path(path));
    }

    template <typename find_function>
    auto module_definition::find_by_relative_path(const cstring &path, find_function find_in_module) {
        const bool starts_at_global_module = path.begins_with(spelling::modules::module_separator);
        const auto module_path = path_utils::get_parent_namespace_from_path(path);
        const auto name_in_module = path_utils::get_object_from_path(path);

        using result_type = decltype(find_in_module(*this, name_in_module));

        for (module_definition *start_module = this; start_module != nullptr; start_module = start_module->p_parent_module) {
            if (starts_at_global_module && start_module->p_parent_module != nullptr) {
                continue;
            }

            auto *const found_module = start_module->find_namespace(module_path);

            if (found_module == nullptr) {
                continue;
            }

            if (auto found_definition = find_in_module(*found_module, name_in_module)) {
                return found_definition;
            }
        }

        return static_cast<result_type>(nullptr);
    }

    module_definition *module_definition::find_namespace_by_relative_path(const cstring &relative_path) {
        if (relative_path.is_empty()) {
            return this;
        }
        return find_by_relative_path(relative_path, [](module_definition &module, const cstring &module_name) {
            return module.find_namespace(module_name);
        });
    }

    type_definition *module_definition::find_type_by_absolute_path(const cstring &path, const size_t generic_parameter_count) {
        auto *const found_module = find_parent_module(path);

        if (found_module == nullptr) {
            return nullptr;
        }

        return found_module->p_type_names.find(found_module->p_child_types, path_utils::get_object_from_path(path), [&path, generic_parameter_count](const type_definition &type) {
            return type.full_path == path && type.generic_parameter_count == generic_parameter_count;
        });
    }

    type_definition *module_definition::find_type_by_relative_path(const cstring &path, const size_t generic_parameter_count) {
        return find_by_relative_path(path, [generic_parameter_count](module_definition &module, const cstring &type_name) -> type_definition * {
            return module.p_type_names.find(module.p_child_types, type_name, [generic_parameter_count](const type_definition &type) { return type.generic_parameter_count == generic_parameter_count; });
        });
    }

    std::vector<type_definition *> module_definition::find_types_by_relative_path(const cstring &path) {
        std::vector<type_definition *> types;
        find_by_relative_path(path, [&types](module_definition &module, const cstring &type_name) -> module_definition * {
            types = module.p_type_names.find_all(module.p_child_types, type_name);

            return types.empty() ? nullptr : &module;
        });

        return types;
    }

    function_definition *module_definition::find_function_by_absolute_path(const cstring &path) {
        if (auto *const found_module = find_parent_module(path)) {
            const auto has_path = [&path](const function_definition &function) { return function.full_path == path; };

            if (auto *const found_function = found_module->p_function_names.find(found_module->p_child_functions, path_utils::get_object_from_path(path), has_path)) {
                return found_function;
            }
        }

        //a struct can have the same path as a module, so this is not an alternative for the module
        const auto type_path = path_utils::get_parent_namespace_from_path(path);

        if (auto *const found_module = find_parent_module(type_path)) {
            const auto has_path = [&type_path](const type_definition &type) { return type.full_path == type_path; };

            for (auto *const type : found_module->p_type_names.find_all(found_module->p_child_types, path_utils::get_object_from_path(type_path), has_path)) {
                for (auto &child_method : type->methods) {
                    if (child_method.full_path == path) {
                        return &child_method;
                    }
                }
            }
        }

        return nullptr;
    }

    function_definition *module_definition::find_function_by_relative_path(const cstring &path) {
        const auto functions = find_functions_by_relative_path(path);
        return functions.empty() ? nullptr : functions.front();
    }

    std::vector<function_definition *> module_definition::find_functions_by_relative_path(const cstring &path) {
        std::vector<function_definition *> functions;
        find_by_relative_path(path, [&functions](module_definition &module, const cstring &function_name) -> module_definition * {
            functions = module.p_function_names.find_all(module.p_child_functions, function_name);

            //a struct in a nearer module hides the functions with its name in the modules around it
            const bool has_struct = module.p_type_names.find(module.p_child_types, function_name) != nullptr;

            return functions.empty() && !has_struct ? nullptr : &module;
        });

        return functions;
    }

    variable_definition *module_definition::find_variable_by_absolute_path(const cstring &path) {
        auto *const found_module = find_parent_module(path);
        return found_module == nullptr ? nullptr : found_module->find_variable(path_utils::get_object_from_path(path));
    }

    variable_definition *module_definition::find_variable_by_relative_path(const cstring &path) {
        variable_definition *found_variable = nullptr;
        find_by_relative_path(path, [&found_variable](module_definition &module, const cstring &variable_name) -> module_definition * {
            found_variable = module.find_variable(variable_name);

            //a function or struct in a nearer module hides the variables with its name in the modules around it
            const bool has_other_definition = module.p_function_names.find(module.p_child_functions, variable_name) != nullptr
                                              || module.p_type_names.find(module.p_child_types, variable_name) != nullptr;

            return found_variable == nullptr && !has_other_definition ? nullptr : &module;
        });

        return found_variable;
    }

    module_definition *module_definition::add_child_module(const cstring &full_module_path) {
        auto *const found_parent_module = find_parent_module(full_module_path);

        if (found_parent_module == nullptr) {
            return nullptr;
        }

        //a module can be opened again: all parts together form one module
        const auto module_name = path_utils::get_object_from_path(full_module_path);

        if (auto *const existing_module = found_parent_module->find_namespace(module_name)) {
            return existing_module;
        }

        return &found_parent_module->p_child_modules->emplace_back(module_name, path_utils::remove_global_prefix(full_module_path), found_parent_module);
    }

    type_definition *module_definition::add_child_type(const type_definition &type) {
        auto *const found_module = find_namespace_by_absolute_path(type.module_path);

        if (found_module == nullptr) {
            return nullptr;
        }

        auto &added_type = found_module->p_child_types.emplace_back(type);
        added_type.attach_to_module(*found_module);

        return &added_type;
    }

    function_definition *module_definition::add_child_function(const function_definition &func) {
        if (func.is_method) {
            return func.related_type != nullptr ? func.related_type->add_method(func) : nullptr;
        }

        auto *const found_module = find_namespace_by_absolute_path(func.parent_path);

        if (found_module == nullptr) {
            return nullptr;
        }

        auto &added_function = found_module->p_child_functions.emplace_back(func);
        added_function.parent_path = found_module->full_path;
        added_function.full_path = path_utils::remove_global_prefix(found_module->full_path + spelling::modules::module_separator + func.name);
        added_function.related_module = found_module;

        return &added_function;
    }

    void module_definition::add_variable(const variable_definition &variable) {
        variable_definition::append_to(variables, variable);
        variables.back().related_module = this;
    }

    variable_definition *module_definition::find_variable(const cstring &name) {
        return p_variable_names.find(variables, name, [](const variable_definition &variable) { return !variable.is_in_block; });
    }

    variable_definition *module_definition::find_variable_in_block(const cstring &name) {
        return p_variable_names.find(variables, name, [](const variable_definition &variable) { return variable.is_in_block && variable.is_visible; });
    }

    variable_definition *module_definition::find_variable_at(const cstring &name, const size_t name_token_index) {
        return p_variable_names.find(variables, name, [name_token_index](const variable_definition &variable) { return variable.type_declaration.token_index_to == name_token_index; });
    }

    bool module_definition::has_variable_before(const cstring &name, const size_t name_token_index) {
        return p_variable_names.find(variables, name, [name_token_index](const variable_definition &variable) { return !variable.is_in_block && variable.type_declaration.token_index_to < name_token_index; }) != nullptr;
    }

    void module_definition::hide_variables_from(const size_t variable_index) {
        variable_definition::hide_from(variables, variable_index);
        p_variable_names.leave_out_from(variables, variable_index);
    }
} // shade
