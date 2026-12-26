//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "document_outline.hpp"

#include <algorithm>

#include <utility>

#include <compiler/frontend/meta/function_kind.hpp>

#include "../declaration_text.hpp"
#include "../definition_finder.hpp"

namespace shade {
    namespace {
        struct located_item {
            source_range range;
            outline_item item;
        };

        class item_collector {
            private:
                program_analysis &p_analysis;
                const std::filesystem::path &p_path;
                std::vector<located_item> p_items;

            public:
                item_collector(program_analysis &analysis, const std::filesystem::path &path) : p_analysis(analysis), p_path(path) {
                }

                void add(const cstring &name, const outline_kind kind, const found_definition &definition, const source_range &range, const source_position &name_position) {
                    if (range.start.line == 0 || p_analysis.get_path(range.start) != p_path) {
                        return;
                    }

                    //the next parts of a module have the name of the first one, which is somewhere else
                    const bool has_name = range.contains(name_position) && p_analysis.get_path(name_position) == p_path;

                    p_items.push_back({.range = range, .item = {
                        .name = name.to_std_string(),
                        .detail = declaration_text::get(definition),
                        .kind = kind,
                        .range = p_analysis.get_place(range).range,
                        .name_range = p_analysis.get_token_place(has_name ? name_position : range.start).range,
                        .children = {}
                    }});
                }

                /// For a definition without a range of its own.
                void add(const cstring &name, const outline_kind kind, const found_definition &definition, const source_position &name_position) {
                    add(name, kind, definition, {.start = name_position, .end = name_position}, name_position);
                }

                /// Puts each item in the smallest one around it.
                std::vector<outline_item> create_tree() {
                    std::ranges::stable_sort(p_items, {}, [](const located_item &item) { return item.range.start; });
                    std::vector<outline_item> roots;
                    std::vector<located_item> open_items;

                    const auto close_last = [&roots, &open_items] {
                        auto item = std::move(open_items.back().item);
                        open_items.pop_back();
                        (open_items.empty() ? roots : open_items.back().item.children).push_back(std::move(item));
                    };

                    for (auto &item : p_items) {
                        while (!open_items.empty() && !open_items.back().range.contains(item.range.start)) {
                            close_last();
                        }

                        open_items.push_back(std::move(item));
                    }

                    while (!open_items.empty()) {
                        close_last();
                    }

                    return roots;
                }
        };

        outline_kind get_kind(const function_definition &function) {
            if (function.kind != function_kind::function) {
                return outline_kind::constructor;
            }

            return function.related_type != nullptr ? outline_kind::method : outline_kind::function;
        }

        void add_variables(item_collector &items, const module_definition &module) {
            for (const auto &variable : module.variables) {
                if (!variable.is_in_block) {
                    items.add(variable.name, outline_kind::variable, &variable, variable.name_position);
                }
            }
        }
    }

    std::vector<outline_item> document_outline::get(program_analysis &analysis, const std::filesystem::path &real_path) {
        auto &structure = analysis.get_program_structure();
        item_collector items(analysis, real_path);
        add_variables(items, *structure.get_global_module());

        for (const auto *const module : structure.get_modules()) {
            for (const auto &range : module->ranges) {
                items.add(module->name, outline_kind::module_definition, module, range, module->name_position);
            }

            add_variables(items, *module);
        }

        for (auto *const type : structure.get_types()) {
            if (!definition_finder::is_in_source(*type)) {
                continue;
            }

            items.add(type->name, type->is_enum ? outline_kind::enum_type : outline_kind::struct_type, type, type->range, type->name_position);

            for (const auto &field : type->fields) {
                items.add(field.name, outline_kind::field, &field, field.name_position);
            }

            for (const auto &entry : type->enum_entries) {
                items.add(entry.name, outline_kind::enum_entry, found_enum_entry{.type = type, .entry = &entry}, entry.name_position);
            }
        }

        for (const auto *const function : structure.get_functions()) {
            if (definition_finder::is_in_source(*function)) {
                items.add(function->name, get_kind(*function), function, function->range, function->name_position);
            }
        }

        return items.create_tree();
    }
} // shade
