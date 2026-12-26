//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "completion_list.hpp"

#include <cstddef>
#include <ranges>
#include <set>
#include <string>
#include <utility>

#include <compiler/frontend/lang/spelling.hpp>
#include <compiler/frontend/meta/function_kind.hpp>
#include <compiler/frontend/meta/type_checker.hpp>
#include <shared/utils/cstring.hpp>

#include "../declaration_text.hpp"
#include "../definition_finder.hpp"
#include "../name_reader.hpp"

namespace shade {
    namespace {
        /// Collects the items from the nearest scope to the farthest. A name hides the same name in a farther scope.
        class item_collector {
            private:
                std::vector<completion_item> p_items;
                std::set<std::string> p_hidden_names;
                std::set<std::string> p_names_of_scope;

            public:
                void add(const cstring &name, const completion_kind kind, const found_definition &definition) {
                    auto text = name.to_std_string();

                    if (text.empty() || p_hidden_names.contains(text)) {
                        return;
                    }

                    p_names_of_scope.insert(text);
                    p_items.push_back({.name = std::move(text), .kind = kind, .detail = declaration_text::get(definition)});
                }

                void end_scope() {
                    p_hidden_names.merge(p_names_of_scope);
                    p_names_of_scope.clear();
                }

                std::vector<completion_item> take() {
                    return std::move(p_items);
                }
        };

        void add_members(item_collector &items, const type_definition &type, const cursor_place &place) {
            const bool can_use_private = place.function != nullptr ? type_checker::can_access_private(type, place.function) : type_checker::is_inside_struct(type, place.type);

            for (const auto &field : type.fields) {
                if (field.name_position.line != 0 && (!field.is_private || can_use_private)) {
                    items.add(field.name, completion_kind::field, &field);
                }
            }

            for (const auto &method : type.methods) {
                if (method.kind == function_kind::function && method.name_position.line != 0 && (!method.is_private || can_use_private)) {
                    items.add(method.name, completion_kind::method, &method);
                }
            }

            items.end_scope();
        }

        void add_entries(item_collector &items, const type_definition &type) {
            for (const auto &entry : type.enum_entries) {
                items.add(entry.name, completion_kind::enum_entry, found_enum_entry{.type = &type, .entry = &entry});
            }

            items.end_scope();
        }

        /// Everything directly in the module that the code at the cursor can use.
        void add_contents(item_collector &items, const module_definition &module, program_structure &structure, const cursor_place &place) {
            const auto can_be_used = [&module, &place](const auto &definition) {
                return type_checker::check_declaration_access(definition.name, definition.is_private, module, *place.module).has_value();
            };

            for (const auto &variable : module.variables) {
                if (!variable.is_in_block && can_be_used(variable)) {
                    items.add(variable.name, completion_kind::variable, &variable);
                }
            }

            for (const auto *const function : structure.get_functions()) {
                if (function->related_module == &module && function->related_type == nullptr && definition_finder::is_in_source(*function) && can_be_used(*function)) {
                    items.add(function->name, completion_kind::function, function);
                }
            }

            for (auto *const type : structure.get_types()) {
                if (type->related_module == &module && (type->is_primitive || definition_finder::is_in_source(*type)) && can_be_used(*type)) {
                    items.add(type->name, type->is_enum ? completion_kind::enum_type : completion_kind::struct_type, type);
                }
            }

            for (const auto *const child_module : structure.get_modules()) {
                if (child_module->get_parent_module() == &module && can_be_used(*child_module)) {
                    items.add(child_module->name, completion_kind::module_definition, child_module);
                }
            }

            items.end_scope();
        }

        /// From the last one to the first, so that the nearest one hides an earlier one with the same name.
        void add_variables(item_collector &items, const auto &variables, const source_position &position, const auto &is_candidate) {
            for (const variable_definition &variable : variables | std::views::reverse) {
                if (variable.name_position.line != 0 && variable.name_position < position && is_candidate(variable)) {
                    items.add(variable.name, completion_kind::variable, &variable);
                    items.end_scope();
                }
            }
        }

        void add_everything(item_collector &items, program_structure &structure, const cursor_place &place) {
            for (const auto *function = place.function; function != nullptr; function = function->get_surrounding_function()) {
                add_variables(items, function->variables, place.position, [](const variable_definition &) { return true; });

                for (const auto &argument : function->arguments) {
                    items.add(argument.name, completion_kind::variable, &argument);
                }

                items.end_scope();
            }

            if (const auto *const type = definition_finder::get_surrounding_struct(place)) {
                add_members(items, *type, place);
                add_entries(items, *type);
            } else {
                add_variables(items, place.module->variables, place.position, [](const variable_definition &variable) { return variable.is_in_block; });
            }

            for (const module_definition *module = place.module; module != nullptr; module = module->get_parent_module()) {
                add_contents(items, *module, structure, place);
            }
        }

        void add_contents_of_path(item_collector &items, const cstring &path, program_structure &structure, const cursor_place &place) {
            auto &start_module = path.is_empty() ? *structure.get_global_module() : *place.module;

            if (const auto *const module = start_module.find_namespace_by_relative_path(path)) {
                add_contents(items, *module, structure, place);
                return;
            }

            for (const auto *const type : place.module->find_types_by_relative_path(path)) {
                add_entries(items, *type);
            }
        }
    }

    std::vector<completion_item> completion_list::get(program_analysis &analysis, const editor_cursor &cursor) {
        const auto [tokens, can_be_name] = cursor.text.read_before(cursor.position);
        const auto place_in_file = cursor.text.get_position(cursor.position);
        const auto position = analysis.find_position(cursor.path, place_in_file);

        if (!can_be_name || !position) {
            return {};
        }

        //the editor also asks after the first half of `::`
        const bool is_half_separator = !tokens.empty() && tokens.back().has_spelling(spelling::conditional::inline_if_else_symbol) && tokens.back().position.line == place_in_file.line && tokens.back().position.column + 1 == place_in_file.column;

        if (is_half_separator) {
            return {};
        }

        auto &structure = analysis.get_program_structure();
        const definition_finder finder(structure);
        const auto place = finder.find_place(*position);
        const size_t token_count = tokens.size();
        item_collector items;

        if (token_count > 0 && tokens.back().has_spelling(spelling::structs::member_access)) {
            const auto parts = token_count > 1 ? name_reader::read(tokens, token_count - 2) : std::nullopt;
            const auto type = parts ? finder.find_type(*parts, place) : std::nullopt;

            if (type && type->type != nullptr && !type->is_array()) {
                add_members(items, *type->type, place);
            }
        } else if (token_count > 0 && tokens.back().has_spelling(spelling::modules::module_separator)) {
            const auto parts = token_count > 1 ? name_reader::read(tokens, token_count - 2) : std::nullopt;

            //without a name in front of it, the path starts at the global module
            if (!parts || parts->size() == 1) {
                add_contents_of_path(items, parts ? parts->front().text : cstring::empty(), structure, place);
            }
        } else {
            add_everything(items, structure, place);
        }

        return items.take();
    }
} // shade
