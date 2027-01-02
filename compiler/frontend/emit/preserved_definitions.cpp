//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "preserved_definitions.hpp"

#include <cstddef>

#include "../ast/ast_node.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"
#include "bytecode_emitter.hpp"

namespace shade {
    preserved_definitions::preserved_definitions(program_structure &structure) {
        for (const auto *const type : structure.get_types()) {
            if (type->has_preserve_attribute()) {
                add_struct(*type);
            }
        }

        for (const auto *const function : structure.get_functions()) {
            if (function->has_preserve_attribute()) {
                add_function(*function);
            }
        }

        while (!p_unvisited_definitions.empty()) {
            const auto definition = p_unvisited_definitions.back();
            p_unvisited_definitions.pop_back();
            std::visit([this](const auto *const unvisited) { visit(*unvisited); }, definition);
        }
    }

    void preserved_definitions::add_function(const function_definition &function) {
        //the types of a function without code are not always complete
        if (bytecode_emitter::has_code(function) && p_functions.insert(&function).second) {
            p_unvisited_definitions.emplace_back(&function);
        }
    }

    void preserved_definitions::add_struct(const type_definition &type) {
        if (type.is_struct && !type.is_template() && p_structs.insert(&type).second) {
            p_unvisited_definitions.emplace_back(&type);
        }
    }

    void preserved_definitions::add_struct_of(const type_expression &type) {
        if (type.type != nullptr) {
            add_struct(*type.type);
        }
    }

    void preserved_definitions::visit(const function_definition &function) {
        for (const auto &parameter : function.arguments) {
            add_struct_of(parameter.type);

            //a constructor that runs for a zero value has no call in the AST
            if (parameter.default_value != nullptr) {
                visit(*parameter.default_value);
            }
        }

        add_struct_of(function.return_type);

        if (function.related_type != nullptr) {
            add_struct(*function.related_type);
        }

        for (const auto &node : *function.ast) {
            visit(node);
        }
    }

    void preserved_definitions::visit(const type_definition &type) {
        for (const auto &field : type.fields) {
            add_struct_of(field.type_declaration);

            //it is a part of the code of each constructor
            if (field.variable_expression != nullptr) {
                visit(*field.variable_expression);
            }
        }

        for (const auto &method : type.methods) {
            add_function(method);
        }
    }

    void preserved_definitions::visit(const ast_node &node) {
        if (node.related_type_expression != nullptr) {
            add_struct_of(*node.related_type_expression);
        }

        const size_t argument_count = node.get_argument_node_count();

        if (const auto *const function = node.related_function_definition) {
            add_function(*function);

            //an argument that is left out is not in the AST, but the call creates its value. An external function is not visited itself.
            for (size_t index = argument_count; node.type == ast_node_types::function_call && !node.is_function_value && index < function->arguments.size(); ++index) {
                visit(*function->arguments[index].default_value);
            }
        }

        for (size_t index = 0; index < argument_count; ++index) {
            visit(node.get_argument_node(index));
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            visit(node.get_child_node(index));
        }
    }

    bool preserved_definitions::contains(const function_definition &function) const {
        return p_functions.contains(&function);
    }

    bool preserved_definitions::contains(const type_definition &type) const {
        return p_structs.contains(&type);
    }
} // shade
