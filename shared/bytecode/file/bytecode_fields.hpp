//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_FIELDS_HPP
#define SHADE_BYTECODE_FIELDS_HPP

#include <concepts>
#include <type_traits>

#include "../bytecode_block.hpp"
#include "../bytecode_function.hpp"
#include "../bytecode_program.hpp"
#include "../c_signature.hpp"
#include "../c_value_type.hpp"
#include "../callable_function.hpp"
#include "../constructor_description.hpp"
#include "../enum_description.hpp"
#include "../external_function.hpp"
#include "../external_library.hpp"
#include "../field_description.hpp"
#include "../function_declaration.hpp"
#include "../function_signature.hpp"
#include "../function_type_description.hpp"
#include "../instruction.hpp"
#include "../simd_data.hpp"
#include "../struct_description.hpp"
#include "../test_description.hpp"

namespace shade {
    /// The struct that a file contains, which is `const` when it is written.
    template <typename type, typename expected>
    concept stored_struct = std::same_as<std::remove_const_t<type>, expected>;

    /// The fields of each struct in the order of the file, for a `byte_writer` or a `byte_reader`. A new field does not compile until it is added here, because the names in brackets must be all fields of the struct. See /docs/compiler/code-generation/bytecode-file.md#layout.
    template <typename byte_stream>
    class bytecode_fields {
        private:
            byte_stream &p_bytes;

            void exchange_all(auto &...values) {
                (exchange(values), ...);
            }

            void exchange_fields(stored_struct<bytecode_program> auto &program) {
                auto &[functions, start_function, end_function, module_variables, constant_data, external_functions, callable_functions, tests, structs, enums, function_types, release_object_function, release_value_function, release_function_value_function, release_host_value_function, share_text_function, release_text_function, signatures, simd_rows, files, is_debug_build, is_test_build] = program;
                exchange_all(functions, start_function, end_function, module_variables, constant_data, external_functions, callable_functions, tests, structs, enums, function_types, release_object_function, release_value_function, release_function_value_function, release_host_value_function, share_text_function, release_text_function, signatures, simd_rows, files, is_debug_build, is_test_build);
            }

            void exchange_fields(stored_struct<simd_data> auto &data) {
                auto &[rows] = data;
                exchange_all(rows);
            }

            void exchange_fields(stored_struct<module_variable> auto &variable) {
                auto &[path, size, alignment] = variable;
                exchange_all(path, size, alignment);
            }

            void exchange_fields(stored_struct<bytecode_function> auto &function) {
                auto &[name, signature, slots, blocks, register_types, operands, targets, positions, variable_argument_types, reports_at_caller, is_macro, is_preserved] = function;
                exchange_all(name, signature, slots, blocks, register_types, operands, targets, positions, variable_argument_types, reports_at_caller, is_macro, is_preserved);
            }

            void exchange_fields(stored_struct<function_signature> auto &signature) {
                auto &[parameters, results, has_object] = signature;
                exchange_all(parameters, results, has_object);
            }

            void exchange_fields(stored_struct<stack_slot> auto &slot) {
                auto &[size, alignment] = slot;
                exchange_all(size, alignment);
            }

            void exchange_fields(stored_struct<bytecode_block> auto &block) {
                auto &[parameters, instructions] = block;
                exchange_all(parameters, instructions);
            }

            void exchange_fields(stored_struct<instruction> auto &current) {
                auto &[fixed_value, result, first_operand, reference, position, operand_count, operation, type, result_count] = current;
                exchange_all(fixed_value);
                p_bytes.exchange_optional_number(result);
                exchange_all(first_operand, reference);
                p_bytes.exchange_optional_number(position);
                exchange_all(operand_count, operation, type, result_count);
            }

            void exchange_fields(stored_struct<block_target> auto &target) {
                auto &[block, first_argument, argument_count] = target;
                exchange_all(block, first_argument, argument_count);
            }

            void exchange_fields(stored_struct<bytecode_position> auto &position) {
                auto &[file, line] = position;
                exchange_all(file, line);
            }

            void exchange_fields(stored_struct<c_value_type> auto &value) {
                auto &[type, structure] = value;
                exchange_all(type, structure);
            }

            void exchange_fields(stored_struct<c_struct> auto &value) {
                auto &[size, alignment, floating_point_type] = value;
                exchange_all(size, alignment, floating_point_type);
            }

            void exchange_fields(stored_struct<external_function> auto &function) {
                auto &[kind, declaration, signature, c_signature, libraries] = function;
                exchange_all(kind, declaration, signature, c_signature, libraries);
            }

            void exchange_fields(stored_struct<function_declaration> auto &declaration) {
                auto &[path, parameter_types, return_type] = declaration;
                exchange_all(path, parameter_types, return_type);
            }

            void exchange_fields(stored_struct<c_signature> auto &signature) {
                auto &[parameters, result, has_variable_arguments] = signature;
                exchange_all(parameters, result, has_variable_arguments);
            }

            void exchange_fields(stored_struct<external_library> auto &library_place) {
                auto &[only_for, library, name] = library_place;
                exchange_all(only_for, library, name);
            }

            void exchange_fields(stored_struct<callable_function> auto &callable) {
                auto &[declaration, function] = callable;
                exchange_all(declaration, function);
            }

            void exchange_fields(stored_struct<test_description> auto &test) {
                auto &[path, function, position] = test;
                exchange_all(path, function, position);
            }

            void exchange_fields(stored_struct<struct_description> auto &description) {
                auto &[path, size, alignment, fields, step_function, step_count, constructors, has_zero_value, zero_value_function, is_preserved] = description;
                exchange_all(path, size, alignment, fields, step_function, step_count, constructors, has_zero_value, zero_value_function, is_preserved);
            }

            void exchange_fields(stored_struct<field_description> auto &field) {
                auto &[name, type, offset] = field;
                exchange_all(name, type, offset);
            }

            void exchange_fields(stored_struct<constructor_description> auto &constructor) {
                auto &[parameter_types, function] = constructor;
                exchange_all(parameter_types, function);
            }

            void exchange_fields(stored_struct<enum_description> auto &description) {
                auto &[path, integer_type, zero_value] = description;
                exchange_all(path, integer_type, zero_value);
            }

            void exchange_fields(stored_struct<function_type_description> auto &description) {
                auto &[name, function] = description;
                exchange_all(name, function);
            }

        public:
            explicit bytecode_fields(byte_stream &bytes) : p_bytes(bytes) {
            }

            /// Writes or reads the value with everything in it.
            void exchange(auto &value) {
                const auto exchange_inner_value = [this](auto &inner_value) { exchange(inner_value); };

                if constexpr (requires { exchange_fields(value); }) {
                    exchange_fields(value);
                } else if constexpr (requires { p_bytes.exchange(value, exchange_inner_value); }) {
                    p_bytes.exchange(value, exchange_inner_value);
                } else {
                    p_bytes.exchange(value);
                }
            }
    };
} // shade

#endif //SHADE_BYTECODE_FIELDS_HPP
