//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "definition_finder.hpp"

#include <algorithm>
#include <ranges>
#include <type_traits>
#include <utility>

#include <compiler/frontend/lang/path_utils.hpp>
#include <compiler/frontend/lang/spelling.hpp>
#include <compiler/frontend/meta/function_kind.hpp>
#include <compiler/frontend/meta/function_type.hpp>
#include <compiler/frontend/meta/source_range.hpp>

namespace shade {
    namespace {
        /// Whether the name is in the source, and not only in something that was generated.
        bool has_place(const source_position &name_position) {
            return name_position.line != 0;
        }

        /// The last variable with the name that is declared before the position. Several blocks can have a variable with the same name.
        const variable_definition *find_variable_before(const auto &variables, const cstring &name, const source_position &position, const auto &is_candidate) {
            const variable_definition *found_variable = nullptr;

            for (const variable_definition &variable : variables) {
                const bool is_later = found_variable == nullptr || found_variable->name_position < variable.name_position;

                if (variable.name == name && has_place(variable.name_position) && variable.name_position <= position && is_later && is_candidate(variable)) {
                    found_variable = &variable;
                }
            }

            return found_variable;
        }

        std::optional<type_expression> get_known_type(const type_expression &type) {
            return type.is_valid && !type.is_void() ? std::optional(type) : std::nullopt;
        }

        /// Empty if the definition is not a value.
        std::optional<type_expression> get_type_of(const found_definition &definition) {
            if (const auto *const *const variable = std::get_if<const variable_definition *>(&definition)) {
                return get_known_type((*variable)->type_declaration);
            }

            if (const auto *const *const argument = std::get_if<const function_argument *>(&definition)) {
                return get_known_type((*argument)->type);
            }

            return std::nullopt;
        }

        /// The type of the result, if it is the same for everything that can be called.
        std::optional<type_expression> get_call_type(const std::vector<found_definition> &definitions, const std::optional<type_expression> &type) {
            if (type) {
                return type->is_function() ? get_known_type(type->function->return_type) : std::nullopt;
            }

            std::optional<type_expression> call_type;

            for (const auto &definition : definitions) {
                std::optional<type_expression> candidate;

                if (const auto *const *const function = std::get_if<const function_definition *>(&definition)) {
                    candidate = get_known_type((*function)->return_type);
                } else if (auto *const *const called_type = std::get_if<type_definition *>(&definition)) {
                    candidate = type_expression{.type = *called_type};
                }

                const bool is_different = call_type && candidate && candidate->get_name() != call_type->get_name();

                if (!candidate || is_different) {
                    return std::nullopt;
                }

                call_type = candidate;
            }

            return call_type;
        }

        std::vector<found_definition> to_found_definitions(const auto &definitions) {
            return definitions | std::views::transform([](const auto &definition) { return found_definition(definition); }) | std::ranges::to<std::vector>();
        }
    }

    definition_finder::definition_finder(program_structure &structure) : p_structure(structure) {
    }

    bool definition_finder::is_in_source(const type_definition &type) {
        return type.generic_type == nullptr && !type.generated_from && has_place(type.name_position);
    }

    bool definition_finder::is_in_source(const function_definition &function) {
        return function.generic_function == nullptr && has_place(function.name_position) && (function.related_type == nullptr || is_in_source(*function.related_type));
    }

    type_definition *definition_finder::get_surrounding_struct(const cursor_place &place) {
        if (place.function == nullptr) {
            return place.type;
        }

        const auto &function = place.function->get_source_function();

        //a lambda in a module-level statement has no struct around it
        return function.is_lambda() ? nullptr : function.related_type;
    }

    std::vector<source_position> definition_finder::get_positions(const found_definition &definition) {
        if (const auto *const *const module = std::get_if<const module_definition *>(&definition)) {
            auto positions = (*module)->ranges | std::views::transform(&source_range::start) | std::ranges::to<std::vector>();

            //only the first part has the place of its name
            if (!positions.empty()) {
                positions.front() = (*module)->name_position;
            }

            return positions;
        }

        const auto position = std::visit([]<typename definition_type>(const definition_type &found) {
            if constexpr (std::is_same_v<definition_type, found_enum_entry>) {
                return found.entry->name_position;
            } else {
                return found->name_position;
            }
        }, definition);

        return has_place(position) ? std::vector{position} : std::vector<source_position>();
    }

    std::vector<found_definition> definition_finder::find_members(type_definition &type, const cstring &name) {
        std::vector<found_definition> members;

        for (const auto &field : type.fields) {
            if (field.name == name && has_place(field.name_position)) {
                members.emplace_back(&field);
            }
        }

        for (const auto &method : type.methods) {
            if (method.name == name && method.kind == function_kind::function && has_place(method.name_position)) {
                members.emplace_back(&method);
            }
        }

        return members;
    }

    cursor_place definition_finder::find_place(const source_position &position) const {
        cursor_place place = {.position = position, .module = p_structure.get_global_module()};
        source_position start_of_function;

        for (const auto *const function : p_structure.get_functions()) {
            //a lambda in an instance has the same place as that in the template
            const bool is_candidate = is_in_source(*function) || (function->is_lambda() && is_in_source(function->get_source_function()));

            if (is_candidate && function->range.contains(position) && start_of_function <= function->range.start) {
                place.function = function;
                start_of_function = function->range.start;
            }
        }

        for (auto *const type : p_structure.get_types()) {
            if (is_in_source(*type) && type->range.contains(position)) {
                place.type = type;
            }
        }

        source_position start_of_module;

        for (auto *const module : p_structure.get_modules()) {
            for (const auto &range : module->ranges) {
                if (range.contains(position) && start_of_module <= range.start) {
                    place.module = module;
                    start_of_module = range.start;
                }
            }
        }

        return place;
    }

    std::vector<found_definition> definition_finder::find_in_modules(const cstring &path, module_definition &module) const {
        if (const auto *const variable = module.find_variable_by_relative_path(path)) {
            return {variable};
        }

        if (const auto functions = module.find_functions_by_relative_path(path); !functions.empty()) {
            return to_found_definitions(functions);
        }

        if (const auto types = module.find_types_by_relative_path(path); !types.empty()) {
            return to_found_definitions(types);
        }

        if (const auto *const found_module = module.find_namespace_by_relative_path(path)) {
            return {found_module};
        }

        //the last name can be that of an enum, as in `color::red`
        const auto entry_name = path_utils::get_object_from_path(path);
        const auto type_path = path_utils::get_parent_namespace_from_path(path);

        if (!type_path.is_empty()) {
            for (const auto *const type : module.find_types_by_relative_path(type_path)) {
                if (const auto *const entry = type->find_enum_entry(entry_name)) {
                    return {found_enum_entry{.type = type, .entry = entry}};
                }
            }
        }

        return {};
    }

    std::vector<found_definition> definition_finder::find_name(const cstring &name, const cursor_place &place) const {
        for (const auto *function = place.function; function != nullptr; function = function->get_surrounding_function()) {
            if (const auto *const variable = find_variable_before(function->variables, name, place.position, [](const variable_definition &) { return true; })) {
                return {variable};
            }

            for (const auto &argument : function->arguments) {
                if (argument.name == name && has_place(argument.name_position)) {
                    return {&argument};
                }
            }
        }

        if (auto *const type = get_surrounding_struct(place)) {
            if (auto members = find_members(*type, name); !members.empty()) {
                return members;
            }

            if (const auto *const entry = type->find_enum_entry(name)) {
                return {found_enum_entry{.type = type, .entry = entry}};
            }
        }

        if (place.function == nullptr || place.function->get_source_function().is_lambda()) {
            if (const auto *const variable = find_variable_before(place.module->variables, name, place.position, [](const variable_definition &candidate) { return candidate.is_in_block; })) {
                return {variable};
            }
        }

        return find_in_modules(name, *place.module);
    }

    definition_finder::resolved_part definition_finder::resolve(const std::span<const name_part> parts, const cursor_place &place) const {
        resolved_part current;

        for (const auto &[kind, text] : parts) {
            resolved_part next;

            switch (kind) {
                case name_part_kind::name:
                    if (text == spelling::structs::keyword_this) {
                        if (auto *const type = get_surrounding_struct(place)) {
                            next = {.definitions = {type}, .type = type_expression{.type = type}};
                        }
                    } else {
                        next.definitions = find_name(text, place);
                    }
                    break;
                case name_part_kind::member:
                    if (current.type && current.type->type != nullptr && !current.type->is_array()) {
                        next.definitions = find_members(*current.type->type, text);
                    }
                    break;
                case name_part_kind::call:
                    next.type = get_call_type(current.definitions, current.type);
                    break;
                case name_part_kind::index:
                    if (current.type && current.type->is_array()) {
                        next.type = get_known_type(current.type->get_element_type());
                    }
                    break;
            }

            if (!next.type && next.definitions.size() == 1) {
                next.type = get_type_of(next.definitions.front());
            }

            if (next.definitions.empty() && !next.type) {
                return {};
            }

            current = std::move(next);
        }

        return current;
    }

    std::vector<found_definition> definition_finder::find(const std::span<const name_part> parts, const cursor_place &place) const {
        return resolve(parts, place).definitions;
    }

    std::optional<type_expression> definition_finder::find_type(const std::span<const name_part> parts, const cursor_place &place) const {
        return resolve(parts, place).type;
    }
} // shade
