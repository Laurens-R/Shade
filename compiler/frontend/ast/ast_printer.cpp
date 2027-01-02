//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "ast_printer.hpp"

#include <format>
#include <utility>
#include <vector>

#include <shared/spelling.hpp>

#include "../../../shared/bytecode/bytecode_number.hpp"
#include "../../../shared/utils/quoted_text.hpp"
#include "../compile_context.hpp"
#include "../compiler_exception.hpp"
#include "../lexer/language_token.hpp"
#include "../meta/constant_evaluator.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"
#include "../source/source_table.hpp"
#include "ast_node.hpp"
#include "variable_identity.hpp"

namespace shade {
    namespace {
        constexpr size_t spaces_per_level = 2;

        std::string_view get_name(const ast_node_types type) {
            switch (type) {
                case ast_node_types::alloc: return "alloc";
                case ast_node_types::array_alloc: return "array_alloc";
                case ast_node_types::array_list: return "array_list";
                case ast_node_types::assignment: return "assignment";
                case ast_node_types::begin_precedence: return "begin_precedence";
                case ast_node_types::binary_logic: return "binary_logic";
                case ast_node_types::block: return "block";
                case ast_node_types::break_statement: return "break_statement";
                case ast_node_types::byte_length: return "byte_length";
                case ast_node_types::conditional: return "conditional";
                case ast_node_types::conditional_else_if: return "conditional_else_if";
                case ast_node_types::conditional_else: return "conditional_else";
                case ast_node_types::conditional_expression: return "conditional_expression";
                case ast_node_types::constant_reference: return "constant_reference";
                case ast_node_types::constant_value: return "constant_value";
                case ast_node_types::continue_statement: return "continue_statement";
                case ast_node_types::conversion: return "conversion";
                case ast_node_types::empty: return "empty";
                case ast_node_types::end_precedence: return "end_precedence";
                case ast_node_types::enum_value: return "enum_value";
                case ast_node_types::exit_statement: return "exit_statement";
                case ast_node_types::extern_c_function_call: return "extern_c_function_call";
                case ast_node_types::extern_function_call: return "extern_function_call";
                case ast_node_types::free_statement: return "free_statement";
                case ast_node_types::function_call: return "function_call";
                case ast_node_types::function_definition: return "function_definition";
                case ast_node_types::increment: return "increment";
                case ast_node_types::initializer_list: return "initializer_list";
                case ast_node_types::lambda: return "lambda";
                case ast_node_types::length_of_statement: return "length_of_statement";
                case ast_node_types::loop_for: return "loop_for";
                case ast_node_types::loop_foreach: return "loop_foreach";
                case ast_node_types::loop_while: return "loop_while";
                case ast_node_types::member_access: return "member_access";
                case ast_node_types::module_definition: return "module_definition";
                case ast_node_types::move: return "move";
                case ast_node_types::null_value: return "null_value";
                case ast_node_types::operation: return "operation";
                case ast_node_types::return_statement: return "return_statement";
                case ast_node_types::simd_call: return "simd_call";
                case ast_node_types::sizeof_statement: return "sizeof_statement";
                case ast_node_types::subscript: return "subscript";
                case ast_node_types::substring: return "substring";
                case ast_node_types::structure_definition: return "structure_definition";
                case ast_node_types::this_reference: return "this_reference";
                case ast_node_types::unknown: return "unknown";
                case ast_node_types::variable_definition: return "variable_definition";
                case ast_node_types::variable_reference: return "variable_reference";
                case ast_node_types::zero_value: return "zero_value";
            }

            throw compiler_exception("ast_printer: this type of node has no name.");
        }

        /// Empty if the node is not a variable.
        std::string_view get_name(const variable_kind kind) {
            switch (kind) {
                case variable_kind::none: return "";
                case variable_kind::parameter: return "parameter";
                case variable_kind::local: return "local variable";
                case variable_kind::field: return "field";
                case variable_kind::module: return "module variable";
            }

            throw compiler_exception("ast_printer: this kind of variable has no name.");
        }

        /// The type of a declaration can be unknown after an error, or if it depends on a generic argument.
        std::string get_declared_type(const type_expression &type) {
            return type.is_void() ? "unknown" : type.get_name().to_std_string();
        }

        /// Empty if the type of the value is not known, or if the node has no value.
        std::string get_value_type(const ast_node &node) {
            if (node.related_type_expression != nullptr) {
                return node.related_type_expression->get_name().to_std_string();
            }

            return node.related_type != nullptr ? node.related_type->full_path.to_std_string() : "";
        }

        /// The function as in a call: with the types of its parameters, which tell overloads apart.
        std::string describe_called_function(const function_definition &function) {
            std::vector<type_expression> types;

            for (const auto &argument : function.arguments) {
                types.push_back(argument.type);
            }

            return std::format("{}({})", function.full_path.to_std_string_view(), type_expression::get_names(types));
        }

        std::string describe_declaration(const variable_definition &variable) {
            std::string text = std::format("{} {}", get_declared_type(variable.type_declaration), variable.name.to_std_string_view());

            if (variable.is_private) {
                text += ", private";
            }

            if (variable.has_errors) {
                text += ", error";
            }

            return text;
        }

        /// Whether nothing has been parsed here: the left operand of an operator that only has a right one, or a default value in an instance that is not used.
        bool is_missing(const ast_node &node) {
            return node.type == ast_node_types::unknown && node.token == nullptr && node.node_state == ast_node_state::ok;
        }
    }

    ast_printer::ast_printer(const source_table &sources) : p_sources(sources) {
    }

    void ast_printer::add_line(const size_t depth, const std::string_view line) {
        p_text.append(depth * spaces_per_level, ' ');
        p_text += line;
        p_text += '\n';
    }

    std::string ast_printer::describe(const ast_node &node) const {
        std::string text(get_name(node.type));

        //an empty text is a value as well
        if (!node.value.is_empty() || node.type == ast_node_types::constant_value) {
            text += " " + get_quoted_text(node.value.to_std_string_view());
        }

        if (const auto type = get_value_type(node); !type.empty()) {
            text += ": " + type;
        }

        if (const auto kind = get_name(node.variable.kind); !kind.empty()) {
            text += std::format(", {} {}", kind, node.variable.index);
        }

        if (node.related_function_definition != nullptr) {
            const bool is_called = node.type == ast_node_types::function_call && !node.is_function_value;
            text += std::format(", {} {}", is_called ? "calls" : "function value", describe_called_function(*node.related_function_definition));
        }

        if (node.is_postfix) {
            text += ", postfix";
        }

        if (node.constant_value != nullptr) {
            text += ", constant";
        }

        if (node.depends_on_generic) {
            text += ", depends on a generic argument";
        }

        if (const auto integer_type = constant_evaluator::get_integer_type(node.related_type); node.integer_bits && integer_type) {
            text += std::format(", known value {}", constant_evaluator::get_text(*node.integer_bits, *integer_type).to_std_string_view());
        }

        if (node.measured_type != nullptr) {
            text += ", measures " + get_declared_type(*node.measured_type);
        }

        if (!node.positions.empty()) {
            text += ", positions";

            for (const auto position : node.positions) {
                text += std::format(" {}", position);
            }
        }

        if (node.node_state == ast_node_state::compiler_error) {
            text += ", error";
        }

        if (node.token != nullptr) {
            const auto &position = node.token->position;
            text += std::format(" at {}:{}:{}", get_index(p_sources.get_file(position)), position.line, position.column);
        }

        return text;
    }

    void ast_printer::add_node(const ast_node &node, const size_t depth, const std::string_view label) {
        add_line(depth, std::string(label) + describe(node));

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            add_node(node.get_argument_node(index), depth + 1, std::format("argument {}: ", index));
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            const auto &child = node.get_child_node(index);

            if (index > 0 || !is_missing(child)) {
                add_node(child, depth + 1);
            }
        }
    }

    void ast_printer::add_files() {
        const auto &files = p_sources.get_files();
        add_line(0, "files:");

        for (size_t index = 0; index < files.size(); ++index) {
            add_line(1, std::format("{}: {}", index, get_quoted_text(files[index].to_std_string_view())));
        }
    }

    void ast_printer::add_module(const module_definition &module) {
        std::string header = module.get_parent_module() == nullptr ? "global module" : std::format("{} {}", spelling::modules::keyword_module, module.full_path.to_std_string_view());

        if (module.is_private) {
            header += ", private";
        }

        if (module.has_errors) {
            header += ", error";
        }

        p_text += '\n';
        add_line(0, header);

        for (size_t index = 0; index < module.variables.size(); ++index) {
            add_line(1, std::format("variable {}: {}", index, describe_declaration(module.variables[index])));
        }

        if (module.ast != nullptr) {
            for (const auto &node : *module.ast) {
                add_node(node, 1);
            }
        }
    }

    void ast_printer::add_type(const type_definition &type) {
        std::string header = std::format("{} {}", type.is_enum ? spelling::enums::keyword_enum : spelling::structs::keyword_struct, type.full_path.to_std_string_view());

        if (type.is_private) {
            header += ", private";
        }

        if (type.is_template()) {
            header += ", template";
        }

        if (type.generated_from) {
            header += ", generated";
        }

        if (type.has_errors) {
            header += ", error";
        }

        p_text += '\n';
        add_line(0, header);

        for (const auto &entry : type.enum_entries) {
            add_line(1, std::format("{} = {}", entry.name.to_std_string_view(), constant_evaluator::get_text(entry.value, type.enum_type).to_std_string_view()));
        }

        for (size_t index = 0; index < type.fields.size(); ++index) {
            const auto &field = type.fields[index];
            add_line(1, std::format("field {}: {}", index, describe_declaration(field)));

            if (field.variable_expression != nullptr && !is_missing(*field.variable_expression)) {
                add_node(*field.variable_expression, 2);
            }
        }
    }

    void ast_printer::add_function(const function_definition &function) {
        std::string parameters;
        const auto add_parameter = [&parameters](const std::string_view text) {
            if (!parameters.empty()) {
                parameters += std::format("{} ", spelling::functions::func_argument_separator);
            }

            parameters += text;
        };

        for (const auto &argument : function.arguments) {
            add_parameter(std::format("{} {}", get_declared_type(argument.type), argument.name.to_std_string_view()));
        }

        if (function.has_variable_arguments) {
            add_parameter(spelling::functions::variable_arguments);
        }

        std::string header = std::format("function {}{}{}{}", function.full_path.to_std_string_view(), spelling::functions::begin_arguments, parameters, spelling::functions::end_arguments);

        if (function.has_return_type) {
            header += std::format(" {} {}", spelling::functions::func_return_type, get_declared_type(function.return_type));
        }

        if (function.is_private) {
            header += ", private";
        }

        if (function.is_external) {
            header += ", external";
        }

        if (function.is_generic()) {
            header += ", template";
        }

        if (function.get_generated_origin()) {
            header += ", generated";
        }

        if (function.generic_function != nullptr && !function.is_used) {
            header += ", not used";
        }

        if (function.has_errors) {
            header += ", error";
        }

        p_text += '\n';
        add_line(0, header);

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const auto &argument = function.arguments[index];

            if (argument.default_value != nullptr && !is_missing(*argument.default_value)) {
                add_line(1, std::format("default value of parameter {}:", index));
                add_node(*argument.default_value, 2);
            }
        }

        if (function.ast != nullptr) {
            for (const auto &node : *function.ast) {
                add_node(node, 1);
            }
        }
    }

    std::string ast_printer::print(compile_context &context) {
        ast_printer printer(context.get_source_table());
        auto &structure = context.get_program_structure();
        printer.add_files();
        printer.add_module(*structure.get_global_module());

        for (const auto *const module : structure.get_modules()) {
            printer.add_module(*module);
        }

        for (const auto *const type : structure.get_types()) {
            if (!type->is_primitive) {
                printer.add_type(*type);
            }
        }

        for (const auto *const function : structure.get_functions()) {
            printer.add_function(*function);
        }

        return std::move(printer.p_text);
    }
} // shade
