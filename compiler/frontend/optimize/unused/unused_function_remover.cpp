//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_function_remover.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../function_references.hpp"
#include "exchanged_types.hpp"

namespace shade {
    namespace {
        /// Adds the functions that are needed from the start.
        void add_first_functions(const bytecode_program &program, needed_parts &parts) {
            parts.add_kept_function(program.start_function);
            parts.add_kept_function(program.end_function);

            for (const auto &test : program.tests) {
                parts.add_kept_function(test.function);
            }

            for (size_t index = 0; index < program.functions.size(); ++index) {
                if (program.functions[index].is_preserved) {
                    parts.add_kept_function(create_number<function_number>(index));
                }
            }

            for (size_t index = 0; index < program.structs.size(); ++index) {
                const auto &type = program.structs[index];

                if (!type.is_preserved) {
                    continue;
                }

                parts.add_struct(index);
                parts.add_kept_function(type.step_function);
                parts.add_kept_function(type.zero_value_function);

                for (const auto &constructor : type.constructors) {
                    parts.add_kept_function(constructor.function);
                }
            }
        }
    }

    void unused_function_remover::clear_descriptions(bytecode_program &program, const needed_parts &parts) {
        for (size_t index = 0; index < program.structs.size(); ++index) {
            if (!parts.has_struct(index)) {
                for_each_struct_function(program.structs[index], [](std::optional<function_number> &function) { function.reset(); });
            }
        }
    }

    needed_parts unused_function_remover::find_needed_parts(const bytecode_program &program) {
        needed_parts parts(program);
        exchanged_types types(program, parts);
        std::vector<bool> is_external_visited(program.external_functions.size(), false);
        add_first_functions(program, parts);

        const auto visit_function = [&](const size_t index) {
            types.visit_function(create_number<function_number>(index));

            for (const auto &block : program.functions[index].blocks) {
                for (const auto &instruction : block.instructions) {
                    if (refers_to_function(instruction)) {
                        parts.add_used_function(create_number<function_number>(instruction.reference));
                    } else if (instruction.operation == opcode::call_external && !is_external_visited[instruction.reference]) {
                        is_external_visited[instruction.reference] = true;
                        const auto &external = program.external_functions[instruction.reference];

                        //C never owns anything of Shade
                        if (external.kind != external_function_kind::c_library) {
                            types.add_declaration(external.declaration);
                        }
                    }
                }
            }
        };

        while (const auto part = parts.take_new_part()) {
            switch (part->kind) {
                case needed_part_kind::function:
                    visit_function(part->index);
                    break;
                case needed_part_kind::exchanged_struct:
                    types.visit_struct(part->index);
                    break;
                case needed_part_kind::exchanged_function_type:
                    types.visit_function_type(part->index);
                    break;
            }
        }

        return parts;
    }

    void unused_function_remover::run(bytecode_program &program) {
        const auto parts = find_needed_parts(program);
        clear_descriptions(program, parts);

        if (parts.has_all_functions()) {
            return;
        }

        const auto is_removed = [&parts](const auto &entry) { return !parts.has_function(entry.function); };
        std::erase_if(program.callable_functions, is_removed);
        std::erase_if(program.function_types, is_removed);

        std::vector<function_number> new_numbers(program.functions.size());
        std::vector<bytecode_function> functions;

        for (size_t index = 0; index < new_numbers.size(); ++index) {
            if (parts.has_function(create_number<function_number>(index))) {
                new_numbers[index] = create_number<function_number>(functions.size());
                functions.push_back(std::move(program.functions[index]));
            }
        }

        program.functions = std::move(functions);

        const auto update_number = [&new_numbers](function_number &function) {
            function = new_numbers[get_index(function)];
        };

        for (auto &function : program.functions) {
            for_each_called_function(function, update_number);
        }

        for (auto &callable : program.callable_functions) {
            update_number(callable.function);
        }

        for (auto &test : program.tests) {
            update_number(test.function);
        }

        for (auto &type : program.function_types) {
            update_number(type.function);
        }

        for_each_optional_function(program, [&](std::optional<function_number> &function) {
            if (function && !parts.has_function(*function)) {
                function.reset();
            } else if (function) {
                update_number(*function);
            }
        });
    }
} // shade
