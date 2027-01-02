//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_limit_check.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <string_view>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/function_type_description.hpp>
#include <shared/bytecode/module_variable_layout.hpp>
#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

#include "../ast/ast_node.hpp"
#include "../compile_context.hpp"
#include "../compile_options.hpp"
#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/module_statement.hpp"
#include "../meta/program_structure.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/variable_definition.hpp"
#include "bytecode_emitter.hpp"
#include "definition_numbers.hpp"
#include "function_context.hpp"
#include "lifetimes/step_function_emitter.hpp"
#include "struct_function_emitter.hpp"
#include "tested_functions.hpp"
#include "texts/share_function_emitter.hpp"

namespace shade {
    namespace {
        void log_too_large(compile_context &context, const source_position &position, const std::string_view name, const size_t size, const size_t maximum_size) {
            context.log_error(position, cstring(std::format("{} too large. The size is {}, and at most {} is possible.", name, size, maximum_size)));
        }

        /// The size of a function that releases a struct, or that writes its zero value, follows from its fields.
        void log_too_many_fields(compile_context &context, const std::string_view function_name) {
            const auto types = context.get_program_structure().get_types();

            //the function that releases the same struct is always larger, so there already is an error
            if (std::ranges::any_of(types, [function_name](const type_definition *definition) { return share_function_emitter::get_function_name(*definition) == function_name; })) {
                return;
            }

            const auto is_zero_value = [function_name](const type_definition *definition) { return struct_function_emitter::get_zero_value_name(*definition) == function_name; };
            const auto type = std::ranges::find_if(types, [&](const type_definition *definition) { return !definition->is_template() && (step_function_emitter::get_function_name(*definition) == function_name || is_zero_value(definition)); });

            if (type == types.end()) {
                throw compiler_exception(std::format("bytecode_limit_check: the function `{}` is too large, but does not belong to a struct.", function_name));
            }

            const auto &position = (*type)->name_position;
            context.log_error(position, cstring(std::format("The struct `{}` has too many fields {}.", (*type)->full_path.to_std_string_view(), is_zero_value(*type) ? "with a default value" : "that must be released")));
        }

        /// An instance has no place of its own in the source.
        source_position get_position(const function_definition &function) {
            return function.is_used ? function.first_use : function.end_of_body;
        }
    }

    namespace {
        /// The function around an external one has a name that is not in the source.
        std::string_view get_name(const function_definition &function) {
            const auto &named_function = function.is_external_function_value() ? *function.generated_from->external_function : function;

            return named_function.full_path.to_std_string_view();
        }

        /// The declaration of a variable of a module. Its number in the bytecode is its index in the list of all of them.
        source_position get_variable_position(program_structure &structure, const size_t number) {
            const auto modules = bytecode_emitter::get_modules(structure);
            std::vector<const variable_definition *> variables;

            for (const auto *const module : modules) {
                for (const auto &variable : module->variables) {
                    if (!variable.is_in_block) {
                        variables.push_back(&variable);
                    }
                }
            }

            for (const auto &[module, node] : get_module_statements(modules)) {
                if (node->type == ast_node_types::variable_definition && number < variables.size() && &module->variables[node->variable.index] == variables[number]) {
                    return function_context::get_position(*node->token);
                }
            }

            //the compiler has added the variable itself
            return {};
        }
    }

    void bytecode_limit_check::check(compile_context &context, const bytecode_program &program) {
        auto &structure = context.get_program_structure();
        const definition_numbers numbers;
        const tested_functions tested(context.get_source_table(), numbers, {.is_test_build = program.is_test_build});
        auto functions = bytecode_emitter::get_functions(structure);
        //the emitter does the same, so the index of each one is its number
        std::erase_if(functions, [&](const function_definition *const function) { return tested.is_left_out(*function); });

        for (size_t index = 0; index < functions.size(); ++index) {
            const size_t size = bytecode_size::get_size(program.functions[index]);

            if (size > limits::maximum_function_size) {
                log_too_large(context, get_position(*functions[index]), std::format("The function `{}` is", get_name(*functions[index])), size, limits::maximum_function_size);
            }
        }

        const auto log_too_large_for_modules = [&](const std::string_view name, const size_t size) {
            const auto *const token = get_module_statements(bytecode_emitter::get_modules(structure)).front().node->token;
            log_too_large(context, function_context::get_position(*token), name, size, limits::maximum_function_size);
        };

        if (program.start_function) {
            const size_t size = bytecode_size::get_size(program.functions[get_index(*program.start_function)]);

            if (size > limits::maximum_function_size) {
                log_too_large_for_modules("All module-level statements together are", size);
            }

            //the functions after it release a type, write its zero value, or call a value of the host. Only the size of one for a struct or function type, and of the end function, depends on the source.
            for (size_t index = get_index(*program.start_function) + 1; index < program.functions.size(); ++index) {
                const size_t function_size = bytecode_size::get_size(program.functions[index]);

                if (function_size <= limits::maximum_function_size) {
                    continue;
                }

                if (program.end_function && index == get_index(*program.end_function)) {
                    log_too_large_for_modules("The code that releases the variables of all modules is", function_size);
                } else if (std::ranges::contains(program.function_types, create_number<function_number>(index), &function_type_description::function)) {
                    //the type has no place of its own, and its name is as long as the list of parameters
                    log_too_large(context, {}, "The call of a function type that the host can use is", function_size, limits::maximum_function_size);
                } else {
                    log_too_many_fields(context, program.functions[index].name);
                }
            }
        }

        if (const auto layout = module_variable_layout::create(program); layout.first_too_large) {
            const auto position = get_variable_position(structure, *layout.first_too_large);
            context.log_error(position, cstring(std::format("There is no room for this variable. The variables of all modules can take at most {} bytes together.", limits::maximum_module_variables_size)));
        }

        const size_t program_size = bytecode_size::get_size(program);

        if (program_size > limits::maximum_program_size) {
            log_too_large(context, {}, "The program is", program_size, limits::maximum_program_size);
        }
    }
} // shade
