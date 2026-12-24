//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "program_checker.hpp"

#include <bit>
#include <cstddef>
#include <format>
#include <utility>

#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/host_function_verifier.hpp>
#include <shared/bytecode/module_variable_layout.hpp>
#include <shared/limits.hpp>

namespace shade {
    program_checker::program_checker(const bytecode_program &program) : p_program(program) {
    }

    void program_checker::check_module_variables() {
        const size_t old_error_count = p_errors.size();

        for (const auto &variable : p_program.module_variables) {
            if (!std::has_single_bit(variable.alignment) || variable.alignment > limits::maximum_alignment) {
                p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("The alignment of the variable is wrong. It must be a power of two, and at most {}.", limits::maximum_alignment), .path = variable.path});
            }
        }

        //the layout divides by the alignment
        if (p_errors.size() > old_error_count) {
            return;
        }

        if (const auto layout = module_variable_layout::create(p_program); layout.first_too_large) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("The variables of the modules are too large. At most {} bytes are possible.", limits::maximum_module_variables_size), .path = p_program.module_variables[*layout.first_too_large].path});
        }
    }

    void program_checker::check_functions() {
        size_t program_size = 0;

        //a wrong declaration would also make the check of the calls unreliable
        if (const auto error = bytecode_verifier::find_declaration_error(p_program)) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = *error, .path = ""});
            return;
        }

        if (const auto error = host_function_verifier::find_error(p_program)) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = *error, .path = ""});
        }

        for (const auto &function : p_program.functions) {
            if (const auto error = bytecode_verifier::find_error(p_program, function)) {
                //the size of incorrect bytecode cannot be determined
                p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = *error, .path = function.name});
                continue;
            }

            const size_t size = bytecode_size::get_size(function);
            program_size += bytecode_size::get_size_in_program(function);

            if (size > limits::maximum_function_size) {
                p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("The function is too large. The size is {}, and at most {} is possible.", size, limits::maximum_function_size), .path = function.name});
            }
        }

        if (program_size > limits::maximum_program_size) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("The program is too large. The size is {}, and at most {} is possible.", program_size, limits::maximum_program_size), .path = ""});
        }

        check_module_variables();

        if (const auto error = bytecode_verifier::find_entry_function_error(p_program)) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = *error, .path = ""});
        }
    }

    std::vector<load_error> program_checker::find_errors(const bytecode_program &program) {
        program_checker checker(program);
        checker.check_functions();

        return std::move(checker.p_errors);
    }
} // shade
