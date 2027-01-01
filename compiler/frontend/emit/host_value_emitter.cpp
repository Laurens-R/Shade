//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "host_value_emitter.hpp"

#include <cstddef>
#include <format>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_declaration.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../meta/function_definition.hpp"
#include "../meta/function_type.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "bytecode_emitter.hpp"
#include "conversions/enum_conversion_emitter.hpp"
#include "function_context.hpp"
#include "function_declarations.hpp"
#include "lifetimes/step_function_emitter.hpp"
#include "type_list_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    namespace {
        //the check of the bytecode needs a position, but an error has that of the caller
        constexpr bytecode_position no_source_position = {.file = file_number{0}, .line = 0};

        /// Adds a function that is not in the source, of which the errors belong to its caller.
        function_number add_function(bytecode_program &program, const std::string &name, const function_signature &signature) {
            const auto number = function_builder::add_function(program, name, signature);
            program.functions[get_index(number)].reports_at_caller = true;

            return number;
        }

        external_function_number add_external_function(bytecode_program &program, external_function function) {
            program.external_functions.push_back(std::move(function));

            return create_number<external_function_number>(program.external_functions.size() - 1);
        }
    }

    host_value_emitter::host_value_emitter(bytecode_program &program, const program_context &context) : p_program(program), p_context(context) {
    }

    void host_value_emitter::add_type(const type_expression &type) {
        if (type.function == nullptr) {
            return;
        }

        const auto name = function_declarations::get_function_type_name(type);

        if (!p_names.insert(name).second) {
            return;
        }

        emit_call_function(type, name);

        for (const auto &parameter : type.function->parameter_types) {
            add_type(parameter);
        }

        add_type(type.function->return_type);
    }

    void host_value_emitter::add_types(const function_definition &function) {
        for (const auto &argument : function.arguments) {
            add_type(argument.type);
        }

        add_type(function.return_type);
    }

    void host_value_emitter::emit_call_function(const type_expression &type, const std::string &name) {
        const auto &function = *type.function;
        const auto &return_type = function.return_type;
        const auto signature = type_translator::get_signature(function);
        function_declaration declaration = {.path = "call a value of the host"};

        for (const auto &parameter : function.parameter_types) {
            declaration.parameter_types.push_back(function_declarations::get_type_name(parameter, true));
        }

        if (!return_type.is_void()) {
            declaration.return_type = function_declarations::get_type_name(return_type, true);
        }

        function_signature external_signature = {.parameters = {bytecode_type::address}, .results = signature.results};
        external_signature.parameters.append_range(signature.parameters);
        const auto external = add_external_function(p_program, {.kind = external_function_kind::host_value_call, .declaration = std::move(declaration), .signature = std::move(external_signature)});

        const auto number = add_function(p_program, std::format("<host {}>", name), signature);
        p_program.function_types.push_back({.name = name, .function = number});
        function_context context(p_program, number, p_context, nullptr);
        auto &builder = context.builder;
        builder.set_position(no_source_position);
        //the object is the last parameter of this function, and the first one of the runtime
        std::vector arguments = {builder.get_parameter(block_number{0}, signature.parameters.size())};

        for (size_t index = 0; index < signature.parameters.size(); ++index) {
            arguments.push_back(builder.get_parameter(block_number{0}, index));
        }

        const auto results = builder.calls.call_external(external, arguments);

        //only a value of Shade is certain to have a name
        if (!return_type.is_array() && type_translator::get_address_level(return_type) == 0 && return_type.type != nullptr && return_type.type->is_enum) {
            enum_conversion_emitter(context).check(results.front(), *return_type.type);
        }

        builder.block_ends.return_values(results);
        builder.finish();
    }

    void host_value_emitter::emit_release_function() {
        const std::string name = "release a value of the host";
        const auto external = add_external_function(p_program, {.kind = external_function_kind::host_value_release, .declaration = {.path = name}, .signature = {.parameters = {bytecode_type::address}}});
        p_program.release_host_value_function = add_function(p_program, name, step_function_emitter::get_signature());
        function_builder builder(p_program, *p_program.release_host_value_function);
        builder.set_position(no_source_position);
        builder.calls.call_external(external, {builder.get_parameter(block_number{0}, 0)});
        builder.block_ends.return_values();
    }

    void host_value_emitter::emit(program_structure &structure, bytecode_program &program, const program_context &context) {
        host_value_emitter emitter(program, context);

        for (const auto *const function : structure.get_functions()) {
            if (function->is_external) {
                emitter.add_types(*function);
            }
        }

        for (const auto *const function : bytecode_emitter::get_functions(structure)) {
            if (function_declarations::is_callable_by_host(*function)) {
                emitter.add_types(*function);
            }
        }

        for (auto *const type : type_list_emitter::get_structs(structure)) {
            for (const auto &field : type->fields) {
                emitter.add_type(field.type_declaration);
            }

            for (const auto *const constructor : type->find_constructors()) {
                if (function_declarations::has_types_of_host(*constructor)) {
                    emitter.add_types(*constructor);
                }
            }
        }

        if (!program.function_types.empty()) {
            emitter.emit_release_function();
        }
    }
} // shade
