//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_emitter.hpp"

#include <cstddef>
#include <utility>

#include "../ast/ast_node.hpp"
#include "../ast/variable_identity.hpp"
#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/module_statement.hpp"
#include "../meta/program_structure.hpp"
#include "function_context.hpp"
#include "type_translator.hpp"

namespace shade {
    bytecode_emitter::bytecode_emitter(program_structure &structure) : p_structure(structure) {
    }

    std::vector<module_definition *> bytecode_emitter::get_modules() const {
        std::vector<module_definition *> modules = {p_structure.get_global_module()};
        modules.append_range(p_structure.get_modules());

        return modules;
    }

    std::vector<const function_definition *> bytecode_emitter::get_functions() const {
        std::vector<const function_definition *> functions;

        for (const auto *const function : p_structure.get_functions()) {
            if (function->ast != nullptr && !function->is_generic()) {
                functions.push_back(function);
            }
        }

        return functions;
    }

    void bytecode_emitter::add_module_variables() {
        for (const auto *const module : get_modules()) {
            for (const auto &variable : module->variables) {
                //one in a block is on the stack of the start function
                if (variable.is_in_block) {
                    continue;
                }

                p_numbers.add_variable(variable, create_number<variable_number>(p_program.module_variables.size()));
                const std::string path = module->full_path.is_empty() ? "" : module->full_path.to_std_string() + std::string(spelling::modules::module_separator);
                p_program.module_variables.push_back({.path = path + variable.name.to_std_string(), .size = variable.type_declaration.get_size(), .alignment = variable.type_declaration.get_alignment()});
            }
        }
    }

    function_number bytecode_emitter::add_function(const cstring &name, const function_signature &signature) {
        const auto number = create_number<function_number>(p_program.functions.size());
        p_program.functions.push_back({.name = name.to_std_string(), .signature = signature});

        return number;
    }

    void bytecode_emitter::emit_function(const function_definition &function) {
        function_context context(p_program, p_numbers.get_function(function), p_numbers);
        auto &builder = context.builder;

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const auto slot = context.add_slot({.kind = variable_kind::parameter, .index = index}, function.arguments[index].type);
            builder.memory.store(builder.constants.slot_address(slot), builder.get_parameter(block_number{0}, index));
        }

        std::vector<const ast_node *> statements;

        for (const auto &node : *function.ast) {
            statements.push_back(&node);
        }

        context.statements.emit_all(statements);

        if (builder.is_block_ended()) {
            return;
        }

        if (function.has_return_type) {
            throw compiler_exception("bytecode_emitter: the end of a function with a return type can be reached.");
        }

        builder.block_ends.return_values();
    }

    void bytecode_emitter::emit_start_function(const function_number number) {
        function_context context(p_program, number, p_numbers);
        auto &builder = context.builder;
        std::vector<const ast_node *> statements;

        for (const auto &statement : get_module_statements(get_modules())) {
            statements.push_back(statement.node);
        }

        context.statements.emit_all(statements);

        if (builder.is_block_ended()) {
            return;
        }

        if (const auto *const main = p_structure.get_function_definition(spelling::functions::main_function)) {
            //the call is not in the source, so it has no line
            builder.set_position({.file = file_number{0}, .line = 0});
            builder.calls.call(p_numbers.get_function(*main), {});
        }

        builder.block_ends.return_values();
    }

    bytecode_program bytecode_emitter::emit(program_structure &structure) {
        bytecode_emitter emitter(structure);
        const auto functions = emitter.get_functions();
        //the source has no name yet, because only a text can be compiled
        emitter.p_program.files.emplace_back();
        emitter.add_module_variables();

        for (const auto *const function : functions) {
            emitter.p_numbers.add_function(*function, emitter.add_function(function->full_path, type_translator::get_signature(*function)));
        }

        const auto start_function = emitter.add_function(cstring::empty(), {});
        emitter.p_program.start_function = start_function;

        for (const auto *const function : functions) {
            emitter.emit_function(*function);
        }

        emitter.emit_start_function(start_function);

        return std::move(emitter.p_program);
    }
} // shade
