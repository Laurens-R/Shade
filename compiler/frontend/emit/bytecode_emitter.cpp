//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_emitter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/host_function_verifier.hpp>
#include <shared/spelling.hpp>

#include "../ast/ast_node.hpp"
#include "../ast/variable_identity.hpp"
#include "../compile_context.hpp"
#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/function_kind.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/module_statement.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/source_position.hpp"
#include "../meta/value_converter.hpp"
#include "../source/source_table.hpp"
#include "creation/field_value_emitter.hpp"
#include "creation/first_value_emitter.hpp"
#include "creation/zero_value_emitter.hpp"
#include "external_function_emitter.hpp"
#include "function_context.hpp"
#include "function_declarations.hpp"
#include "host_value_emitter.hpp"
#include "lifetimes/end_function_emitter.hpp"
#include "places/this_emitter.hpp"
#include "preserved_definitions.hpp"
#include "struct_function_emitter.hpp"
#include "tested_functions.hpp"
#include "type_list_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    bytecode_emitter::bytecode_emitter(compile_context &context) : p_structure(context.get_program_structure()), p_sources(context.get_source_table()), p_zeros(p_structure), p_variable_states(p_program), p_release_functions(p_program), p_texts(p_program), p_text_counts(p_program), p_step_functions(p_program, p_sources, p_numbers, p_text_counts, p_lists), p_share_functions(p_program, p_text_counts) {
    }

    std::vector<module_definition *> bytecode_emitter::get_modules(program_structure &structure) {
        std::vector<module_definition *> modules = {structure.get_global_module()};
        modules.append_range(structure.get_modules());

        return modules;
    }

    bool bytecode_emitter::has_code(const function_definition &function) {
        return function.ast != nullptr && !function.is_generic();
    }

    std::vector<const function_definition *> bytecode_emitter::get_functions(program_structure &structure) {
        std::vector<const function_definition *> functions;

        for (const auto *const function : structure.get_functions()) {
            if (has_code(*function)) {
                functions.push_back(function);
            }
        }

        return functions;
    }

    void bytecode_emitter::add_module_variables() {
        for (const auto *const module : get_modules(p_structure)) {
            for (const auto &variable : module->variables) {
                //one in a block is on the stack of the start function
                if (variable.is_in_block) {
                    continue;
                }

                p_numbers.add_variable(variable, create_number<variable_number>(p_program.module_variables.size()));
                const std::string path = module->full_path.is_empty() ? "" : module->full_path.to_std_string() + std::string(spelling::modules::module_separator);
                p_program.module_variables.push_back({.path = path + variable.name.to_std_string(), .size = std::max(variable.type_declaration.get_size(), size_t{1}), .alignment = variable.type_declaration.get_alignment()});
            }
        }
    }

    void bytecode_emitter::add_external_functions() {
        //also the ones that are never called, because the host must supply them
        for (const auto *const function : p_structure.get_functions()) {
            if (function->is_external) {
                p_numbers.add_external_function(*function, create_number<external_function_number>(p_program.external_functions.size()));
                p_program.external_functions.push_back(external_function_emitter::emit(*function));
            }
        }
    }

    program_context bytecode_emitter::get_context() {
        return {.sources = p_sources, .numbers = p_numbers, .zeros = p_zeros, .variable_states = p_variable_states, .step_functions = p_step_functions, .release_functions = p_release_functions, .texts = p_texts, .text_counts = p_text_counts, .share_functions = p_share_functions, .lists = p_lists};
    }

    void bytecode_emitter::add_parameters(function_context &context) {
        auto &builder = context.builder;
        const auto &function = *context.function;
        size_t next_register = 0;

        const auto get_next_register = [&] {
            return builder.get_parameter(block_number{0}, next_register++);
        };

        if (type_translator::has_result_in_memory(function)) {
            context.result_address = get_next_register();
        }

        const auto store_struct_address = [&] {
            const size_t size = get_size(bytecode_type::address);
            context.this_slot = builder.add_slot(size, size);
            builder.memory.store(builder.constants.slot_address(*context.this_slot), get_next_register());
        };

        if (function.is_method && !function.is_lambda()) {
            store_struct_address();
        }

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const variable_identity variable = {.kind = variable_kind::parameter, .index = index};
            const auto &type = function.arguments[index].type;
            //the function releases its own parameters
            context.scopes.add_variable(variable, type, function.end_of_body);

            //the caller has already made a copy
            if (type_translator::get_storage(type) == storage_kind::in_memory) {
                context.add_variable(variable, get_next_register());
                continue;
            }

            context.add_variable(variable, type);
            const auto address = *context.find_address(variable);
            uint64_t offset = 0;

            for (const auto register_type : type_translator::get_register_types(type)) {
                builder.memory.store(address, get_next_register(), offset);
                offset += get_size(register_type);
            }
        }

        //the object comes after all parameters
        if (function.is_lambda()) {
            store_struct_address();
        }
    }

    void bytecode_emitter::emit_early_values(function_context &context) {
        for (const auto *const module : get_modules(p_structure)) {
            for (const auto &variable : module->variables) {
                const auto &type = variable.type_declaration;

                //a use of a constant gives its value, so a reference to it must do the same
                if (variable.is_constant() && p_variable_states.is_used(variable)) {
                    first_value_emitter(context).emit(value_converter::convert_to_type(*variable.variable_expression, type), type, context.builder.constants.variable_address(p_numbers.get_variable(variable)));
                    continue;
                }

                if (!p_variable_states.is_used(variable) || !p_zeros.exists_before_declaration(type) || zero_values::is_all_zero(type)) {
                    continue;
                }

                //there is no constructor, so the position is not used
                zero_value_emitter(context).emit_in_memory(type, context.builder.constants.variable_address(p_numbers.get_variable(variable)), {});
            }
        }
    }

    void bytecode_emitter::emit_function(const function_definition &function) {
        function_context context(p_program, p_numbers.get_function(function), get_context(), &function);
        auto &builder = context.builder;
        std::vector<const ast_node *> statements;

        for (const auto &node : *function.ast) {
            statements.push_back(&node);
        }

        context.flags.set_statements(statements);
        context.scopes.open_block();
        add_parameters(context);

        if (function.kind == function_kind::constructor) {
            //this refuses a struct that is not supported yet
            type_translator::get_storage({.type = function.related_type});
            field_value_emitter(context).emit_all(*function.related_type, this_emitter(context).emit(), function.end_of_body);
            context.fields.add_flags(statements);
        }

        context.statements.emit_all(statements);
        context.scopes.close();

        if (!builder.is_block_ended()) {
            if (function.has_return_type) {
                throw compiler_exception("bytecode_emitter: the end of a function with a return type can be reached.");
            }

            builder.block_ends.return_values();
        }

        builder.finish();
    }

    std::vector<released_value> bytecode_emitter::emit_start_function(const function_number number) {
        function_context context(p_program, number, get_context(), nullptr);
        auto &builder = context.builder;
        context.scopes.open_statement();
        emit_early_values(context);
        context.scopes.close();
        std::vector<const ast_node *> statements;

        for (const auto &statement : get_module_statements(get_modules(p_structure))) {
            statements.push_back(statement.node);
        }

        context.flags.set_statements(statements);
        context.scopes.open_program();
        context.statements.emit_in_block(statements);
        auto values = context.scopes.take_program_values();

        //then the program always ends with `exit` or never, and nothing is released
        if (builder.is_block_ended()) {
            builder.finish();
            return {};
        }

        //the tests run instead of it
        if (const auto *const main = p_structure.get_function_definition(spelling::functions::main_function); main != nullptr && !p_program.is_test_build) {
            //the call is not in the source, so it has no line
            builder.set_position({.file = file_number{0}, .line = 0});
            builder.calls.call(p_numbers.get_function(*main), {});
        }

        builder.block_ends.return_values();
        builder.finish();

        return values;
    }

    bytecode_program bytecode_emitter::emit(compile_context &context, const compile_options &options) {
        bytecode_emitter emitter(context);
        auto &structure = emitter.p_structure;
        const tested_functions tested(emitter.p_sources, emitter.p_numbers, options);
        auto functions = get_functions(structure);
        std::erase_if(functions, [&](const function_definition *const function) { return tested.is_left_out(*function); });

        for (const auto &file : emitter.p_sources.get_files()) {
            emitter.p_program.files.push_back(file.to_std_string());
        }

        emitter.p_program.is_debug_build = options.is_debug_build;
        emitter.p_program.is_test_build = options.is_test_build;
        emitter.add_module_variables();
        emitter.add_external_functions();
        const preserved_definitions preserved(structure);
        type_list_emitter::emit(structure, preserved, emitter.p_program);

        for (const auto *const function : functions) {
            const auto number = function_builder::add_function(emitter.p_program, function->full_path.to_std_string(), type_translator::get_signature(*function));
            auto &emitted_function = emitter.p_program.functions[get_index(number)];
            emitted_function.reports_at_caller = function->is_external_function_value() || tested.is_check(*function);
            emitted_function.is_macro = function->is_macro();
            emitted_function.is_preserved = preserved.contains(*function);
            emitter.p_numbers.add_function(*function, number);

            if (function_declarations::is_callable_by_host(*function)) {
                emitter.p_program.callable_functions.push_back({.declaration = function_declarations::create(*function), .function = number});
            }
        }

        emitter.p_program.tests = tested.create_list(functions);
        const auto start_function = function_builder::add_function(emitter.p_program, "", {});
        emitter.p_program.start_function = start_function;

        for (const auto *const function : functions) {
            emitter.emit_function(*function);
        }

        end_function_emitter::emit(emitter.p_program, emitter.get_context(), emitter.emit_start_function(start_function));
        emitter.p_share_functions.emit_all(emitter.get_context());
        emitter.p_step_functions.emit_all();
        //these can need step functions that nothing else uses
        struct_function_emitter::emit(structure, emitter.p_program, emitter.get_context());
        emitter.p_step_functions.emit_all();

        //the host can own a function value, and release it
        if (host_function_verifier::uses_function_value(emitter.p_program)) {
            emitter.p_release_functions.get_function_value_function();
        }

        host_value_emitter::emit(structure, emitter.p_program, emitter.get_context());

        return std::move(emitter.p_program);
    }
} // shade
