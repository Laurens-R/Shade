//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "struct_function_emitter.hpp"

#include <algorithm>
#include <cstddef>
#include <format>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "creation/zero_value_emitter.hpp"
#include "definition_numbers.hpp"
#include "function_context.hpp"
#include "function_declarations.hpp"
#include "lifetimes/release_function_emitter.hpp"
#include "lifetimes/release_rules.hpp"
#include "lifetimes/step_function_emitter.hpp"
#include "type_list_emitter.hpp"
#include "type_translator.hpp"
#include "zero_values.hpp"

namespace shade {
    struct_function_emitter::struct_function_emitter(bytecode_program &program, const program_context &context) : p_program(program), p_context(context) {
    }

    std::string struct_function_emitter::get_zero_value_name(const type_definition &type) {
        return std::format("zero value of {}", type.full_path.to_std_string_view());
    }

    bool struct_function_emitter::is_supported(const type_expression &type) {
        try {
            type_translator::get_storage(type);
        } catch (const compiler_exception &) {
            return false;
        }

        return true;
    }

    bool struct_function_emitter::can_emit_zero_value(const type_expression &type) const {
        const auto constructors = p_context.zeros.get_constructors(type);

        return constructors && std::ranges::all_of(*constructors, [this](const function_definition *constructor) {
            return p_context.numbers.has_function(*constructor);
        });
    }

    function_number struct_function_emitter::get_zero_value_function(const type_expression &type) {
        if (!type.type->find_constructors().empty()) {
            if (const auto &constructor = p_context.zeros.get_constructor(type); constructor.arguments.empty()) {
                return p_context.numbers.get_function(constructor);
            }
        }

        const auto number = function_builder::add_function(p_program, get_zero_value_name(*type.type), {.parameters = {bytecode_type::address}, .results = {}});
        function_context context(p_program, number, p_context, nullptr);
        context.scopes.open_block();
        context.scopes.open_statement();
        zero_value_emitter(context).emit_in_memory(type, context.builder.get_parameter(block_number{0}, 0), {});
        context.scopes.close();
        context.scopes.close();
        context.builder.block_ends.return_values();
        context.builder.finish();

        return number;
    }

    void struct_function_emitter::add_functions(type_definition &type, struct_description &description) {
        const type_expression expression{.type = &type};

        if (!is_supported(expression)) {
            return;
        }

        if (const size_t step_count = release_rules::get_step_count(expression); step_count > 0) {
            description.step_count = step_count;
            description.step_function = p_context.step_functions.get_function(expression);
            p_context.release_functions.get_object_function();
            p_context.release_functions.get_value_function();
        }

        for (const auto *const constructor : type.find_constructors()) {
            //only the used constructors of an instance are checked for its type, so another one has no code
            if (!p_context.numbers.has_function(*constructor) || !function_declarations::has_types_of_host(*constructor)) {
                continue;
            }

            description.constructors.push_back({.parameter_types = function_declarations::create(*constructor).parameter_types, .function = p_context.numbers.get_function(*constructor)});
        }

        if (can_emit_zero_value(expression)) {
            description.has_zero_value = true;
            description.zero_value_function = get_zero_value_function(expression);
        }
    }

    void struct_function_emitter::emit(program_structure &structure, bytecode_program &program, const program_context &context) {
        struct_function_emitter emitter(program, context);
        const auto structs = type_list_emitter::get_structs(structure);

        for (size_t index = 0; index < structs.size(); ++index) {
            emitter.add_functions(*structs[index], program.structs[index]);
        }
    }
} // shade
