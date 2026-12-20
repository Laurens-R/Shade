//
// Created by laure on 11/09/2026.
//

#include "module_definition.hpp"

#include <algorithm>

#include "../lang/spelling.hpp"
#include "../lang/path_utils.hpp"
#include "compiler/exceptions.hpp"

namespace shade {
    module_definition::module_definition()
        : _child_modules{std::make_unique<std::deque<module_definition> >()} {}

    module_definition::module_definition(const cstring &module_name, const cstring &module_path, module_definition * parent)
        : _child_modules{std::make_unique<std::deque<module_definition> >()}, name(module_name), full_path{module_path}, _parent_module{parent} {}

    auto module_definition::begin() {
        return _child_modules->begin();
    }

    auto module_definition::end() {
        return _child_modules->end();
    }

    auto module_definition::size()  {
        return _child_modules->size();
    }

    module_definition *module_definition::find_namespace_by_absolute_path(const cstring & path) {
        //first ensure we perform this function at the root module
        if (_parent_module != nullptr) {
            return _parent_module->module_definition::find_namespace_by_absolute_path(path);
        }

        if (path == full_path) return this;

        //the global module has no path, but any other module can be a root as well
        const cstring root_prefix = full_path + spelling::modules::module_seperator;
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

        for (const auto &module_name : path_utils::get_parts_from_path(path)) {
            module_definition *found_child = nullptr;

            for (auto &child_module : *current_module) {
                if (child_module.name == module_name) {
                    found_child = &child_module;
                    break;
                }
            }

            if (found_child == nullptr) return nullptr;
            current_module = found_child;
        }

        return current_module;
    }

    template<typename find_function>
    auto module_definition::find_by_relative_path(const cstring &path, find_function find_in_module) {
        const bool starts_at_global_module = path.begins_with(spelling::modules::module_seperator);
        const auto module_path = path_utils::get_parent_namespace_from_path(path);
        const auto name_in_module = path_utils::get_object_from_path(path);

        using result_type = decltype(find_in_module(*this, name_in_module));

        for (module_definition *start_module = this; start_module != nullptr; start_module = start_module->_parent_module) {
            if (starts_at_global_module && start_module->_parent_module != nullptr) continue;

            module_definition *found_module = start_module->find_namespace(module_path);
            if (found_module == nullptr) continue;

            if (auto found_definition = find_in_module(*found_module, name_in_module)) return found_definition;
        }

        return static_cast<result_type>(nullptr);
    }

    module_definition * module_definition::find_namespace_by_relative_path(const cstring &relative_path) {
        if (relative_path.is_empty()) return this;

        return find_by_relative_path(relative_path, [](module_definition &module, const cstring &module_name) {
            return module.find_namespace(module_name);
        });
    }

    type_definition * module_definition::find_type_by_absolute_path(const cstring &path) {
        if (_parent_module != nullptr) return _parent_module->find_type_by_absolute_path(path);

        module_definition * found_module = this;

        auto parent_namespace = path_utils::get_parent_namespace_from_path(path);
        if (!parent_namespace.is_empty()) {
            found_module = find_namespace_by_absolute_path(parent_namespace);
            if (found_module == nullptr) return nullptr;
        }

        for (auto &type : found_module->_child_types) {
            if (type.full_path == path) {
                return &type;
            }
        }

        return nullptr;
    }

    type_definition * module_definition::find_type_by_relative_path(const cstring &path) {
        return find_by_relative_path(path, [](module_definition &module, const cstring &type_name) -> type_definition * {
            for (auto &type : module._child_types) {
                if (type.name == type_name) return &type;
            }
            return nullptr;
        });
    }

    function_definition * module_definition::find_function_by_absolute_path(const cstring &path) {
        if (_parent_module != nullptr) return _parent_module->find_function_by_absolute_path(path);

        module_definition * found_module = this;

        auto parent_namespace = path_utils::get_parent_namespace_from_path(path);
        if (!parent_namespace.is_empty()) {
            found_module = find_namespace_by_absolute_path(parent_namespace);
        }

        if (found_module != nullptr) {
            for (auto &child_function : found_module->_child_functions) {
                if (child_function.full_path == path) {
                    return &child_function;
                }
            }
        }

        //a struct can have the same path as a module, so this is not an alternative for the module
        if (auto * const found_type = find_type_by_absolute_path(parent_namespace)) {
            for (auto &child_method : found_type->methods) {
                if (child_method.full_path == path) {
                    return &child_method;
                }
            }
        }

        return nullptr;
    }

    function_definition * module_definition::find_function_by_relative_path(const cstring &path) {
        const auto functions = find_functions_by_relative_path(path);
        return functions.empty() ? nullptr : functions.front();
    }

    std::vector<function_definition *> module_definition::find_functions_by_relative_path(const cstring &path) {
        std::vector<function_definition *> functions;
        find_by_relative_path(path, [&functions](module_definition &module, const cstring &function_name) -> module_definition * {
            for (auto &child_function : module._child_functions) {
                if (child_function.name == function_name) {
                    functions.push_back(&child_function);
                }
            }

            //a struct in a nearer module hides the functions with its name in the modules around it
            const bool has_struct = std::ranges::contains(module._child_types, function_name, &type_definition::name);
            return functions.empty() && !has_struct ? nullptr : &module;
        });
        return functions;
    }

    variable_definition * module_definition::find_variable_by_absolute_path(const cstring &path) {
        if (_parent_module != nullptr) return _parent_module->find_variable_by_absolute_path(path);

        module_definition * found_module = this;
        auto parent_namespace = path_utils::get_parent_namespace_from_path(path);

        if (!parent_namespace.is_empty()) {
            found_module = find_namespace_by_absolute_path(parent_namespace);
            if (found_module == nullptr) return nullptr;
        }

        return found_module->find_variable(path_utils::get_object_from_path(path));
    }

    variable_definition * module_definition::find_variable_by_relative_path(const cstring &path) {
        return find_by_relative_path(path, [](module_definition &module, const cstring &variable_name) {
            return module.find_variable(variable_name);
        });
    }

    module_definition *module_definition::add_child_module(const cstring &full_module_path) {
        auto found_parent_module = find_namespace_by_absolute_path(path_utils::get_parent_namespace_from_path(full_module_path));
        if (found_parent_module == nullptr) return nullptr;

        //a module can be opened again: all parts together form one module
        auto module_name = path_utils::get_object_from_path(full_module_path);
        if (auto * const existing_module = found_parent_module->find_namespace(module_name)) return existing_module;

        return &found_parent_module->_child_modules->emplace_back(
            module_name, path_utils::remove_global_prefix(full_module_path), found_parent_module
        );
    }

    type_definition * module_definition::add_child_type(const type_definition &type) {
        auto found_module = find_namespace_by_absolute_path(type.module_path);
        if (found_module == nullptr) return nullptr;

        auto &added_type = found_module->_child_types.emplace_back(type);
        added_type.attach_to_module(*found_module);
        return &added_type;
    }

    function_definition * module_definition::add_child_function(const function_definition &func) {
        if (func.is_method) {
            auto found_type = find_type_by_absolute_path(func.parent_path);
            return found_type != nullptr ? found_type->add_method(func) : nullptr;
        }

        auto found_module = find_namespace_by_absolute_path(func.parent_path);
        if (found_module == nullptr) return nullptr;

        auto &added_function = found_module->_child_functions.emplace_back(func);
        added_function.parent_path = found_module->full_path;
        added_function.full_path = path_utils::remove_global_prefix(found_module->full_path + spelling::modules::module_seperator + func.name);
        added_function.related_module = found_module;

        return &added_function;
    }

    void module_definition::add_variable(variable_definition &var) {
        if (var.type_declaration.is_void()) {
            throw compiler_exception("Internal compiler error: type is null while adding variable");
        }

        var.offset = variables.empty() ? 0 : variables.back().get_offset_for_next(var.type_declaration);
        variables.push_back(var);
    }

    variable_definition * module_definition::find_variable(const cstring &name) {
        for (auto & variable : variables) {
            if (variable.name == name) {
                return &variable;
            }
        }

        return nullptr;
    }
} // shade
