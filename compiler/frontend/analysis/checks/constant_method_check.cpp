//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "constant_method_check.hpp"

#include <cstddef>
#include <format>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../lang/ops_and_actions.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/simd_function.hpp"
#include "../../meta/type_checker.hpp"
#include "../analysis_context.hpp"

namespace shade {
    static bool is_ordinary_method(const function_definition &function) {
        return function.is_method && function.kind == function_kind::function;
    }

    constant_method_check::constant_method_check(analysis_context &context) : p_context(context) {
    }

    uint32_t constant_method_check::get_method_index(const function_definition &method) {
        const auto [entry, is_new] = p_method_indexes.try_emplace(&method, static_cast<uint32_t>(p_methods.size()));

        if (is_new) {
            p_methods.push_back({.function = &method, .calls = {}});
        }

        return entry->second;
    }

    bool constant_method_check::gives_access(const ast_node &value, const type_expression &type) const {
        if (type.is_const || (!type.is_ref && !type.is_ptr())) {
            return false;
        }

        if (value.type == ast_node_types::conditional_expression) {
            return gives_access(value.get_argument_node(1), type) || gives_access(value.get_argument_node(2), type);
        }

        //only the address of an array in the struct gives access: a text never changes, and every other value is an address itself
        if (value.type == ast_node_types::conversion) {
            const auto &operand = value.get_child_node(0);
            return operand.related_type_expression != nullptr && operand.related_type_expression->is_array() && type_checker::is_part_of_this(operand, p_function);
        }

        if (type_checker::is_part_of_this(value, p_function)) {
            return true;
        }

        //a `ptr ptr` refers to the field in which the other `ptr` is stored
        const auto *const value_type = value.related_type_expression;
        const bool is_pointer_to_field = value_type != nullptr && value_type->is_ptr() && value_type->pointer_count + 1 == type.pointer_count;

        return is_pointer_to_field && type_checker::is_stored_in_this(value, p_function);
    }

    bool constant_method_check::moves_part(const ast_node &value) const {
        if (value.type == ast_node_types::conditional_expression) {
            return moves_part(value.get_argument_node(1)) || moves_part(value.get_argument_node(2));
        }

        return type_checker::is_stored_in_this(value, p_function);
    }

    bool constant_method_check::changes_struct(const ast_node &node) const {
        if (node.type == ast_node_types::loop_foreach) {
            const auto &array = node.get_argument_node(1);
            const auto *const type = node.get_argument_node(0).related_type_expression;
            const auto element_type = p_context.get_type_checker().get_foreach_type(array);

            if (type == nullptr || !element_type) {
                return false;
            }

            //the element is not in the AST
            ast_node element;
            element.type = ast_node_types::subscript;
            element.add_child_node(array);
            element.set_type(*element_type);

            return gives_access(element, *type);
        }

        const auto &target = node.get_child_node(0);

        if (node.type == ast_node_types::simd_call) {
            return node.called_simd_function == simd_function::store && type_checker::is_part_of_this(target, p_function);
        }

        if (node.type == ast_node_types::increment) {
            return type_checker::is_part_of_this(target, p_function);
        }

        //this can also be a field of something new, as in an initializer list. `on_variable_use` only gets a field that already exists.
        if (target.type == ast_node_types::variable_reference) {
            return false;
        }

        const auto operation = get_operation_from_spelling(node.value);
        const bool changes_address = operation == ops_and_actions::reference_assignment || operation == ops_and_actions::move_assignment;

        return changes_address ? type_checker::is_stored_in_this(target, p_function) : type_checker::is_part_of_this(target, p_function);
    }

    bool constant_method_check::changes_struct(const value_use &use) const {
        if (use.operation == ops_and_actions::move_assignment) {
            return moves_part(*use.value);
        }

        //what a lambda does with `this` counts by itself
        if (use.place == value_place::captured_variable && use.value->type == ast_node_types::this_reference) {
            return false;
        }

        return use.operation == ops_and_actions::reference_assignment && use.type != nullptr && gives_access(*use.value, *use.type);
    }

    void constant_method_check::add_call(const ast_node &call) {
        const auto *const method = call.related_function_definition;

        if (method == nullptr || call.is_function_value || !is_ordinary_method(*method)) {
            return;
        }

        const auto *const value = call.get_child_node_count() > 0 ? &call.get_child_node(0) : nullptr;

        //a constant field is an error of its own, so it says nothing about the method around it
        if (value != nullptr && type_checker::is_constant_variable(*value)) {
            p_constant_calls.push_back({.method = method, .position = call.token->position, .function = p_function, .module = p_context.get_module()});
        } else if (p_method && (value == nullptr || type_checker::is_part_of_this(*value, p_function))) {
            p_methods[*p_method].calls.push_back(method);
        }
    }

    void constant_method_check::on_function_start(const function_definition &function) {
        const auto &source_function = function.get_source_function();
        p_function = &function;
        p_method = is_ordinary_method(source_function) ? std::optional(get_method_index(source_function)) : std::nullopt;
    }

    void constant_method_check::on_function_end(const function_definition &) {
        p_function = nullptr;
        p_method.reset();
    }

    void constant_method_check::on_node(const ast_node &node) {
        if (node.type == ast_node_types::function_call) {
            add_call(node);
        } else if (p_method && !p_methods[*p_method].changes_struct) {
            p_methods[*p_method].changes_struct = changes_struct(node);
        }
    }

    bool constant_method_check::on_value_use(const value_use &use) {
        if (p_method && !p_methods[*p_method].changes_struct) {
            p_methods[*p_method].changes_struct = changes_struct(use);
        }

        return false;
    }

    void constant_method_check::on_variable_use(const variable_use &use) {
        if (use.action != variable_action::assigned || !p_method) {
            return;
        }

        //the address in a reference is stored in the struct, and not the value that it refers to
        const auto *const type = use.node->related_type_expression;
        const bool has_address = type != nullptr && (type->is_ref || type->is_ptr());

        if (has_address ? type_checker::is_stored_in_this(*use.node, p_function) : type_checker::is_part_of_this(*use.node, p_function)) {
            p_methods[*p_method].changes_struct = true;
        }
    }

    std::vector<std::optional<uint32_t>> constant_method_check::find_changing_methods() const {
        std::vector<std::vector<uint32_t>> callers(p_methods.size());
        std::vector<std::optional<uint32_t>> next_methods(p_methods.size());
        std::vector<uint32_t> found_methods;

        for (uint32_t index = 0; index < p_methods.size(); ++index) {
            const auto &method = p_methods[index];

            //one mistake must not give a second error
            if (method.function->has_errors) {
                continue;
            }

            if (method.changes_struct) {
                next_methods[index] = index;
                found_methods.push_back(index);
            }

            for (const auto *const called_method : method.calls) {
                //one without a body, or with errors, has not been walked
                if (const auto called = p_method_indexes.find(called_method); called != p_method_indexes.end()) {
                    callers[called->second].push_back(index);
                }
            }
        }

        //the list grows while it is being read
        for (size_t index = 0; index < found_methods.size(); ++index) {
            const auto method = found_methods[index];

            for (const auto caller : callers[method]) {
                if (!next_methods[caller]) {
                    next_methods[caller] = method;
                    found_methods.push_back(caller);
                }
            }
        }

        return next_methods;
    }

    bool constant_method_check::is_reported_at_template(const constant_call &call) const {
        if (call.function == nullptr) {
            return false;
        }

        //a method with its own parameters in an instance of a struct has two templates
        for (const auto *definition = call.function->get_source_function().generic_function; definition != nullptr; definition = definition->generic_function) {
            if (p_reported_calls.contains({definition, call.position})) {
                return true;
            }
        }

        return false;
    }

    void constant_method_check::report(const constant_call &call, const std::string &message) {
        if (call.function == nullptr) {
            p_context.enter_module(*call.module);
            p_context.add_error(call.position, cstring(message));
        } else {
            p_context.add_error(*call.function, call.position, cstring(message));
            p_reported_calls.emplace(&call.function->get_source_function(), call.position);
        }
    }

    void constant_method_check::on_program_end() {
        if (p_constant_calls.empty()) {
            return;
        }

        const auto next_methods = find_changing_methods();

        for (const auto &call : p_constant_calls) {
            const auto method = p_method_indexes.find(call.method);

            if (method == p_method_indexes.end() || !next_methods[method->second] || is_reported_at_template(call)) {
                continue;
            }

            std::string names;

            for (auto index = method->second; next_methods[index] != index;) {
                index = *next_methods[index];
                names += std::format("{}`{}`", names.empty() ? "" : ", ", p_methods[index].function->name.to_c_string());
            }

            const auto way = names.empty() ? "" : std::format(" It does so through {}.", names);
            report(call, std::format("The method `{}` changes the value that it is called on, and this is `{}`.{}", call.method->name.to_c_string(), spelling::types::keyword_constant, way));
        }
    }
} // shade
