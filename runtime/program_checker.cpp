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
#include <shared/bytecode/simd_usage.hpp>
#include <shared/limits.hpp>
#include <shared/utils/unicode.hpp>

namespace shade {
    namespace {
        bool is_correct_alignment(const size_t alignment) {
            return std::has_single_bit(alignment) && alignment <= limits::maximum_alignment;
        }
    }

    program_checker::program_checker(const bytecode_program &program) : p_program(program) {
    }

    void program_checker::check_module_variables() {
        const size_t old_error_count = p_errors.size();

        for (const auto &variable : p_program.module_variables) {
            if (!is_correct_alignment(variable.alignment)) {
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

    void program_checker::check_slots(const bytecode_function &function) {
        for (size_t index = 0; index < function.slots.size(); ++index) {
            if (!is_correct_alignment(function.slots[index].alignment)) {
                p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("The alignment of stack slot {} is wrong. It must be a power of two, and at most {}.", index, limits::maximum_alignment), .path = function.name});
            }
        }
    }

    void program_checker::check_constant_data() {
        for (size_t index = 0; index < p_program.constant_data.size(); ++index) {
            if (!unicode::count_characters(p_program.constant_data[index])) {
                p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = std::format("Text {} of the constant data is not valid UTF-8.", index), .path = ""});
            }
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

            check_slots(function);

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
        check_constant_data();

        if (const auto error = bytecode_verifier::find_entry_function_error(p_program)) {
            p_errors.push_back({.kind = load_error_kind::invalid_bytecode, .text = *error, .path = ""});
        }
    }

    void program_checker::check_processor(const processor_features &features) {
        if (!features.supports_code) {
            p_errors.push_back({.kind = load_error_kind::processor_is_not_supported, .text = "Shade needs a processor with AVX.", .path = ""});
        } else if (!features.supports_simd && simd_usage::uses_simd(p_program)) {
            p_errors.push_back({.kind = load_error_kind::processor_is_not_supported, .text = "The program uses SIMD, which needs a processor with AVX2.", .path = ""});
        }
    }

    std::vector<load_error> program_checker::find_errors(const bytecode_program &program, const processor_features &features) {
        program_checker checker(program);
        checker.check_functions();
        checker.check_processor(features);

        return std::move(checker.p_errors);
    }
} // shade
