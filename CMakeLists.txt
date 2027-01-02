cmake_minimum_required(VERSION 4.3)
project(shade VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 26)

if (CMAKE_BUILD_TYPE MATCHES Debug)
    message("Debug - build.")
    add_compile_definitions(BUILD_DEBUG)
elseif (CMAKE_BUILD_TYPE MATCHES RelWithDebInfo)
    message("RelWithDebInfo build.")
    add_compile_definitions(BUILD_DEBRELEASE)
else ()
    message("Release build.")
    add_compile_definitions(BUILD_RELEASE)
endif ()

if (WIN32)
    message("Win32 Build")
    add_compile_definitions(PLATFORM_WINDOWS)
endif ()

if(LINUX)
    message("Win32 Build")
    add_compile_definitions(PLATFORM_LINUX)
endif()

if (APPLE)
    message("Apple Build")
    add_compile_definitions(PLATFORM_MACOS)
endif ()

#the sources and their texts are UTF-8, and MSVC uses the code page of the computer otherwise
if (MSVC)
    add_compile_options(/utf-8)
endif ()

function(shade_configure_warnings target)
    if (MSVC)
        #4100/4101: unreferenced variable, 4804: unsafe bool op, 4189: unused local, 4067: stray tokens.
        target_compile_options(${target} PRIVATE /W4 /wd4100 /wd4101 /wd4804 /wd4189 /wd4067)
    else()
        target_compile_options(${target} PRIVATE
                -Werror
                -Wall
                -Wextra
                -Wshadow
                -Wnon-virtual-dtor
                -Wold-style-cast
                -Wcast-align
                -Wsign-promo
                # -Wno-unused-parameter stays BY DECISION (user, 2026-09-02): the ~15 300 sites are the
                # uniform opcode `Execute(VMState&, VMSharedState&, const VMInstruction&)` signature, an
                # interface, not a defect. The other four suppressions were lifted the same day and
                # their 65 sites fixed at the root.
                -Wno-unused-parameter
        )
        if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            # "declaration ... changes meaning of X" is GCC-only and default-on (a hard error); the
            # codebase deliberately names a member after its enum type (Diagnostic::Severity).
            target_compile_options(${target} PRIVATE -Wno-changes-meaning)
        else()
            # (Clang's -Wunused-private-field is ON, with -Wall; it was suppressed until 2026-09-02.)
        endif()
    endif()
endfunction()

SET( LIB_SHADE_SHARED shared/limits.hpp
        shared/platform.hpp
        shared/spelling.hpp
        shared/toolset_version.cpp
        shared/toolset_version.hpp
        shared/utils/circle_finder.hpp
        shared/utils/circle_finder.cpp
        shared/utils/cstring.hpp
        shared/utils/text_hash.hpp
        shared/utils/cstring.cpp
        shared/utils/dense_enum_map.hpp
        shared/utils/flagutils.hpp
        shared/utils/grouped_values.hpp
        shared/utils/number_text.hpp
        shared/utils/quoted_text.cpp
        shared/utils/quoted_text.hpp
        shared/utils/text_header.hpp
        shared/utils/unicode.hpp
        shared/utils/unicode.cpp
        shared/bytecode/block_dominance.cpp
        shared/bytecode/block_dominance.hpp
        shared/bytecode/block_targets.hpp
        shared/bytecode/block_verifier.cpp
        shared/bytecode/block_verifier.hpp
        shared/bytecode/bytecode_block.hpp
        shared/bytecode/bytecode_function.hpp
        shared/bytecode/bytecode_number.hpp
        shared/bytecode/bytecode_printer.cpp
        shared/bytecode/bytecode_printer.hpp
        shared/bytecode/bytecode_program.hpp
        shared/bytecode/module_variable_layout.cpp
        shared/bytecode/module_variable_layout.hpp
        shared/bytecode/bytecode_type.hpp
        shared/bytecode/bytecode_size.cpp
        shared/bytecode/bytecode_size.hpp
        shared/bytecode/bytecode_verifier.cpp
        shared/bytecode/bytecode_verifier.hpp
        shared/bytecode/c_signature.hpp
        shared/bytecode/c_type.hpp
        shared/bytecode/c_type_verifier.cpp
        shared/bytecode/c_type_verifier.hpp
        shared/bytecode/c_value_type.hpp
        shared/bytecode/callable_function.hpp
        shared/bytecode/enum_description.hpp
        shared/bytecode/external_function.hpp
        shared/bytecode/external_function_verifier.cpp
        shared/bytecode/external_function_verifier.hpp
        shared/bytecode/external_library.hpp
        shared/bytecode/code_place.hpp
        shared/bytecode/declared_type.cpp
        shared/bytecode/declared_type.hpp
        shared/bytecode/field_description.hpp
        shared/bytecode/function_declaration.hpp
        shared/bytecode/function_builder.cpp
        shared/bytecode/function_builder.hpp
        shared/bytecode/function_signature.hpp
        shared/bytecode/function_type_description.hpp
        shared/bytecode/test_description.hpp
        shared/bytecode/host_function_verifier.cpp
        shared/bytecode/host_function_verifier.hpp
        shared/bytecode/instruction.hpp
        shared/bytecode/instruction_effect.hpp
        shared/bytecode/instruction_verifier.cpp
        shared/bytecode/instruction_verifier.hpp
        shared/bytecode/instruction_writer.cpp
        shared/bytecode/instruction_writer.hpp
        shared/bytecode/opcode.hpp
        shared/bytecode/opcode_properties.hpp
        shared/bytecode/opcode_table.hpp
        shared/bytecode/list_storage.hpp
        shared/bytecode/reachable_blocks.cpp
        shared/bytecode/reachable_blocks.hpp
        shared/bytecode/register_verifier.cpp
        shared/bytecode/register_verifier.hpp
        shared/bytecode/runtime_error_kind.hpp
        shared/bytecode/runtime_function.cpp
        shared/bytecode/runtime_function.hpp
        shared/bytecode/simd_data.cpp
        shared/bytecode/simd_data.hpp
        shared/bytecode/simd_shape.hpp
        shared/bytecode/simd_usage.cpp
        shared/bytecode/simd_usage.hpp
        shared/bytecode/source_origin.hpp
        shared/bytecode/constructor_description.hpp
        shared/bytecode/struct_description.hpp
        shared/bytecode/struct_description_verifier.cpp
        shared/bytecode/struct_description_verifier.hpp
        shared/bytecode/typed_instruction.hpp
        shared/bytecode/verification_error.hpp
        shared/bytecode/file/byte_reader.cpp
        shared/bytecode/file/byte_reader.hpp
        shared/bytecode/file/byte_writer.cpp
        shared/bytecode/file/byte_writer.hpp
        shared/bytecode/file/bytecode_fields.hpp
        shared/bytecode/file/bytecode_file.cpp
        shared/bytecode/file/bytecode_file.hpp
        shared/bytecode/file/bytecode_file_error.cpp
        shared/bytecode/file/bytecode_file_error.hpp
        shared/bytecode/file/bytecode_fingerprint.cpp
        shared/bytecode/file/bytecode_fingerprint.hpp
        shared/bytecode/file/checksum.hpp
        shared/bytecode/file/number_encoding.hpp
        shared/bytecode/file/stored_enum.hpp
        shared/bytecode/instructions/block_end_instructions.cpp
        shared/bytecode/instructions/block_end_instructions.hpp
        shared/bytecode/instructions/call_instructions.cpp
        shared/bytecode/instructions/call_instructions.hpp
        shared/bytecode/instructions/check_instructions.cpp
        shared/bytecode/instructions/check_instructions.hpp
        shared/bytecode/instructions/comparison_instructions.cpp
        shared/bytecode/instructions/comparison_instructions.hpp
        shared/bytecode/instructions/constant_instructions.cpp
        shared/bytecode/instructions/constant_instructions.hpp
        shared/bytecode/instructions/conversion_instructions.cpp
        shared/bytecode/instructions/conversion_instructions.hpp
        shared/bytecode/instructions/float_instructions.cpp
        shared/bytecode/instructions/float_instructions.hpp
        shared/bytecode/instructions/integer_instructions.cpp
        shared/bytecode/instructions/integer_instructions.hpp
        shared/bytecode/instructions/memory_instructions.cpp
        shared/bytecode/instructions/memory_instructions.hpp
        shared/bytecode/instructions/simd_instructions.cpp
        shared/bytecode/instructions/simd_instructions.hpp)

SET( LIB_SHADE_COMPILER

       compiler/frontend/parser/parser.cpp
       compiler/frontend/parser/parser.hpp
       compiler/frontend/parser/scanning/range_parser.cpp
       compiler/frontend/parser/scanning/range_parser.hpp
       compiler/frontend/lexer/lexer.hpp
       compiler/frontend/lexer/lexer.cpp
       compiler/frontend/compile_context.cpp
       compiler/frontend/compile_context.hpp
       compiler/frontend/source/source_finder.cpp
       compiler/frontend/source/source_finder.hpp
       compiler/frontend/source/source_loader.cpp
       compiler/frontend/source/source_loader.hpp
       compiler/frontend/source/source_table.cpp
       compiler/frontend/source/source_table.hpp
       compiler/frontend/compiler.cpp
       compiler/frontend/compiler.hpp
       compiler/frontend/meta/type_definition.cpp
       compiler/frontend/meta/type_definition.hpp
       compiler/frontend/meta/layout_state.hpp
       compiler/frontend/meta/array_part.cpp
       compiler/frontend/meta/array_part.hpp
       compiler/frontend/meta/function_type.hpp
       compiler/frontend/meta/definition_builder.cpp
       compiler/frontend/meta/definition_builder.hpp
       compiler/frontend/meta/generated_origin.hpp
       compiler/frontend/meta/generic_scope.cpp
       compiler/frontend/meta/generic_scope.hpp
       compiler/frontend/meta/program_structure.cpp
        compiler/frontend/meta/name_table.hpp
       compiler/frontend/meta/program_structure.hpp
       compiler/frontend/compiler_exception.hpp
       compiler/frontend/meta/function_definition.cpp
       compiler/frontend/meta/function_definition.hpp
       compiler/frontend/meta/attribute_instance.hpp
       compiler/frontend/meta/attribute_kind.hpp
       compiler/frontend/ast/ast_node.cpp
       compiler/frontend/ast/ast_node.hpp
       compiler/frontend/ast/ast_printer.cpp
       compiler/frontend/ast/ast_printer.hpp
       compiler/frontend/ast/variable_identity.hpp
        compiler/frontend/lang/default_value_kind.hpp
        compiler/frontend/lang/loop_part.hpp
        compiler/frontend/lang/ops_and_actions.hpp
       compiler/frontend/meta/module_definition.cpp
       compiler/frontend/meta/module_definition.hpp
       compiler/frontend/lang/path_utils.hpp
        compiler/frontend/parser/scanning/range_keys.hpp
        compiler/frontend/lang/path_utils.cpp
        compiler/frontend/parser/parsing/attribute_parser.cpp
        compiler/frontend/parser/parsing/attribute_parser.hpp
        compiler/frontend/parser/parsing/attributes/alias_attribute.cpp
        compiler/frontend/parser/parsing/attributes/alias_attribute.hpp
        compiler/frontend/parser/parsing/attributes/all_attributes.hpp
        compiler/frontend/parser/parsing/attributes/attribute_context.hpp
        compiler/frontend/parser/parsing/attributes/attribute_properties.hpp
        compiler/frontend/parser/parsing/attributes/attribute_target.cpp
        compiler/frontend/parser/parsing/attributes/attribute_target.hpp
        compiler/frontend/parser/parsing/attributes/external_c_attribute.cpp
        compiler/frontend/parser/parsing/attributes/external_c_attribute.hpp
        compiler/frontend/parser/parsing/attributes/external_declaration.cpp
        compiler/frontend/parser/parsing/attributes/external_declaration.hpp
        compiler/frontend/parser/parsing/attributes/external_host_attribute.cpp
        compiler/frontend/parser/parsing/attributes/external_host_attribute.hpp
        compiler/frontend/parser/parsing/attributes/macro_attribute.cpp
        compiler/frontend/parser/parsing/attributes/macro_attribute.hpp
        compiler/frontend/parser/parsing/attributes/preserve_attribute.hpp
        compiler/frontend/parser/parsing/attributes/test_attribute.cpp
        compiler/frontend/parser/parsing/attributes/test_attribute.hpp
        compiler/frontend/parser/parsing/struct_parser.cpp
        compiler/frontend/parser/parsing/struct_parser.hpp
        compiler/frontend/parser/parsing/typed_declaration_parser.cpp
        compiler/frontend/parser/parsing/typed_declaration_parser.hpp
        compiler/frontend/parser/parsing/type_expression_parser.cpp
        compiler/frontend/parser/parsing/type_expression_parser.hpp
        compiler/frontend/parser/parsing/generic_parameter_parser.cpp
        compiler/frontend/parser/parsing/generic_parameter_parser.hpp
        compiler/frontend/generic_use_scope.hpp
        compiler/frontend/analysis/all_checks.hpp
        compiler/frontend/analysis/analysis_context.cpp
        compiler/frontend/analysis/analysis_context.hpp
        compiler/frontend/analysis/code_analyzer.cpp
        compiler/frontend/analysis/code_analyzer.hpp
        compiler/frontend/analysis/code_walker.hpp
        compiler/frontend/analysis/created_zero_values.cpp
        compiler/frontend/analysis/created_zero_values.hpp
        compiler/frontend/analysis/flow_tracker.cpp
        compiler/frontend/analysis/flow_tracker.hpp
        compiler/frontend/analysis/left_zero_values.cpp
        compiler/frontend/analysis/left_zero_values.hpp
        compiler/frontend/analysis/value_use.hpp
        compiler/frontend/analysis/variable_use.hpp
        compiler/frontend/analysis/written_place.cpp
        compiler/frontend/analysis/written_place.hpp
        compiler/frontend/analysis/checks/array_calculation_check.cpp
        compiler/frontend/analysis/checks/array_calculation_check.hpp
        compiler/frontend/analysis/checks/call_argument_check.cpp
        compiler/frontend/analysis/checks/call_argument_check.hpp
        compiler/frontend/analysis/checks/constant_field_check.cpp
        compiler/frontend/analysis/checks/constant_field_check.hpp
        compiler/frontend/analysis/checks/constant_method_check.cpp
        compiler/frontend/analysis/checks/constant_method_check.hpp
        compiler/frontend/analysis/checks/constructor_field_check.cpp
        compiler/frontend/analysis/checks/constructor_field_check.hpp
        compiler/frontend/analysis/checks/macro_circle_check.cpp
        compiler/frontend/analysis/checks/macro_circle_check.hpp
        compiler/frontend/analysis/checks/module_variable_check.cpp
        compiler/frontend/analysis/checks/module_variable_check.hpp
        compiler/frontend/analysis/checks/move_source_check.cpp
        compiler/frontend/analysis/checks/move_source_check.hpp
        compiler/frontend/analysis/checks/moved_variable_check.cpp
        compiler/frontend/analysis/checks/moved_variable_check.hpp
        compiler/frontend/analysis/checks/null_value_check.cpp
        compiler/frontend/analysis/checks/null_value_check.hpp
        compiler/frontend/analysis/checks/ownership_check.cpp
        compiler/frontend/analysis/checks/ownership_check.hpp
        compiler/frontend/analysis/checks/reference_target_check.cpp
        compiler/frontend/analysis/checks/reference_target_check.hpp
        compiler/frontend/analysis/checks/released_object_check.cpp
        compiler/frontend/analysis/checks/released_object_check.hpp
        compiler/frontend/analysis/checks/return_path_check.cpp
        compiler/frontend/analysis/checks/return_path_check.hpp
        compiler/frontend/analysis/checks/test_use_check.cpp
        compiler/frontend/analysis/checks/test_use_check.hpp
        compiler/frontend/analysis/checks/value_copy_check.cpp
        compiler/frontend/analysis/checks/value_copy_check.hpp
        compiler/frontend/analysis/checks/value_type_check.cpp
        compiler/frontend/analysis/checks/value_type_check.hpp
        compiler/frontend/compile_options.hpp
        compiler/frontend/emit/array_reference_emitter.cpp
        compiler/frontend/emit/array_reference_emitter.hpp
        compiler/frontend/emit/bytecode_emitter.cpp
        compiler/frontend/emit/bytecode_limit_check.cpp
        compiler/frontend/emit/bytecode_limit_check.hpp
        compiler/frontend/emit/bytecode_emitter.hpp
        compiler/frontend/emit/c_type_translator.cpp
        compiler/frontend/emit/c_type_translator.hpp
        compiler/frontend/emit/definition_numbers.cpp
        compiler/frontend/emit/definition_numbers.hpp
        compiler/frontend/emit/emitted_array.hpp
        compiler/frontend/emit/emitted_function.hpp
        compiler/frontend/emit/emitted_value.hpp
        compiler/frontend/emit/expression_emitter.cpp
        compiler/frontend/emit/expression_emitter.hpp
        compiler/frontend/emit/external_function_emitter.cpp
        compiler/frontend/emit/external_function_emitter.hpp
        compiler/frontend/emit/function_declarations.cpp
        compiler/frontend/emit/function_declarations.hpp
        compiler/frontend/emit/host_value_emitter.cpp
        compiler/frontend/emit/host_value_emitter.hpp
        compiler/frontend/emit/function_context.cpp
        compiler/frontend/emit/function_context.hpp
        compiler/frontend/emit/loop_blocks.hpp
        compiler/frontend/emit/place_emitter.cpp
        compiler/frontend/emit/place_emitter.hpp
        compiler/frontend/emit/statement_emitter.cpp
        compiler/frontend/emit/statement_emitter.hpp
        compiler/frontend/emit/texts/character_emitter.cpp
        compiler/frontend/emit/texts/character_emitter.hpp
        compiler/frontend/emit/texts/character_loop_emitter.cpp
        compiler/frontend/emit/texts/character_loop_emitter.hpp
        compiler/frontend/emit/texts/constant_texts.cpp
        compiler/frontend/emit/texts/constant_texts.hpp
        compiler/frontend/emit/texts/emitted_text.hpp
        compiler/frontend/emit/texts/loose_text_emitter.cpp
        compiler/frontend/emit/texts/loose_text_emitter.hpp
        compiler/frontend/emit/texts/share_function_emitter.cpp
        compiler/frontend/emit/texts/share_function_emitter.hpp
        compiler/frontend/emit/texts/substring_emitter.cpp
        compiler/frontend/emit/texts/substring_emitter.hpp
        compiler/frontend/emit/texts/text_comparison_emitter.cpp
        compiler/frontend/emit/texts/text_comparison_emitter.hpp
        compiler/frontend/emit/texts/text_count_emitter.cpp
        compiler/frontend/emit/texts/text_count_emitter.hpp
        compiler/frontend/emit/texts/text_emitter.cpp
        compiler/frontend/emit/texts/text_emitter.hpp
        compiler/frontend/emit/texts/text_join_emitter.cpp
        compiler/frontend/emit/texts/text_join_emitter.hpp
        compiler/frontend/emit/type_translator.cpp
        compiler/frontend/emit/type_translator.hpp
        compiler/frontend/emit/temporary_places.cpp
        compiler/frontend/emit/temporary_places.hpp
        compiler/frontend/emit/preserved_definitions.cpp
        compiler/frontend/emit/preserved_definitions.hpp
        compiler/frontend/emit/tested_functions.cpp
        compiler/frontend/emit/tested_functions.hpp
        compiler/frontend/emit/type_list_emitter.cpp
        compiler/frontend/emit/type_list_emitter.hpp
        compiler/frontend/emit/assignments/array_copy_emitter.cpp
        compiler/frontend/emit/assignments/array_copy_emitter.hpp
        compiler/frontend/emit/assignments/assignment_emitter.cpp
        compiler/frontend/emit/assignments/assignment_emitter.hpp
        compiler/frontend/emit/assignments/compound_assignment_emitter.cpp
        compiler/frontend/emit/assignments/compound_assignment_emitter.hpp
        compiler/frontend/emit/assignments/constructor_fields.cpp
        compiler/frontend/emit/assignments/constructor_fields.hpp
        compiler/frontend/emit/assignments/declaration_emitter.cpp
        compiler/frontend/emit/assignments/declaration_emitter.hpp
        compiler/frontend/emit/assignments/value_assignment_emitter.cpp
        compiler/frontend/emit/assignments/value_assignment_emitter.hpp
        compiler/frontend/emit/calls/argument_emitter.cpp
        compiler/frontend/emit/calls/argument_emitter.hpp
        compiler/frontend/emit/calls/argument_handler.hpp
        compiler/frontend/emit/calls/function_call_emitter.cpp
        compiler/frontend/emit/calls/function_call_emitter.hpp
        compiler/frontend/emit/calls/function_value_call_emitter.cpp
        compiler/frontend/emit/calls/function_value_call_emitter.hpp
        compiler/frontend/emit/conversions/boolean_conversion_emitter.cpp
        compiler/frontend/emit/conversions/boolean_conversion_emitter.hpp
        compiler/frontend/emit/conversions/character_conversion_emitter.cpp
        compiler/frontend/emit/conversions/character_conversion_emitter.hpp
        compiler/frontend/emit/conversions/conversion_emitter.cpp
        compiler/frontend/emit/conversions/conversion_emitter.hpp
        compiler/frontend/emit/conversions/number_conversion_emitter.cpp
        compiler/frontend/emit/conversions/number_conversion_emitter.hpp
        compiler/frontend/emit/creation/zero_value_emitter.cpp
        compiler/frontend/emit/creation/zero_value_emitter.hpp
        compiler/frontend/emit/expressions/arithmetic_emitter.cpp
        compiler/frontend/emit/expressions/arithmetic_emitter.hpp
        compiler/frontend/emit/expressions/bitwise_emitter.cpp
        compiler/frontend/emit/expressions/bitwise_emitter.hpp
        compiler/frontend/emit/expressions/comparison_emitter.cpp
        compiler/frontend/emit/expressions/comparison_emitter.hpp
        compiler/frontend/emit/expressions/conditional_expression_emitter.cpp
        compiler/frontend/emit/expressions/conditional_expression_emitter.hpp
        compiler/frontend/emit/expressions/function_value_emitter.cpp
        compiler/frontend/emit/expressions/function_value_emitter.hpp
        compiler/frontend/emit/expressions/increment_emitter.cpp
        compiler/frontend/emit/expressions/increment_emitter.hpp
        compiler/frontend/emit/expressions/lambda_emitter.cpp
        compiler/frontend/emit/expressions/lambda_emitter.hpp
        compiler/frontend/emit/expressions/literal_emitter.cpp
        compiler/frontend/emit/expressions/literal_emitter.hpp
        compiler/frontend/emit/expressions/logical_emitter.cpp
        compiler/frontend/emit/expressions/logical_emitter.hpp
        compiler/frontend/emit/assignments/move_assignment_emitter.cpp
        compiler/frontend/emit/assignments/move_assignment_emitter.hpp
        compiler/frontend/emit/assignments/moved_value_replacer.cpp
        compiler/frontend/emit/assignments/moved_value_replacer.hpp
        compiler/frontend/emit/assignments/reference_assignment_emitter.cpp
        compiler/frontend/emit/assignments/reference_assignment_emitter.hpp
        compiler/frontend/emit/assignments/value_replacer.cpp
        compiler/frontend/emit/assignments/value_replacer.hpp
        compiler/frontend/emit/assignments/zero_value_replacer.cpp
        compiler/frontend/emit/assignments/zero_value_replacer.hpp
        compiler/frontend/emit/calls/method_call_emitter.cpp
        compiler/frontend/emit/calls/method_call_emitter.hpp
        compiler/frontend/emit/conversions/enum_conversion_emitter.cpp
        compiler/frontend/emit/conversions/enum_conversion_emitter.hpp
        compiler/frontend/emit/conversions/reference_conversion_emitter.cpp
        compiler/frontend/emit/conversions/reference_conversion_emitter.hpp
        compiler/frontend/emit/creation/array_list_emitter.cpp
        compiler/frontend/emit/creation/array_list_emitter.hpp
        compiler/frontend/emit/creation/element_loop.cpp
        compiler/frontend/emit/creation/element_loop.hpp
        compiler/frontend/emit/creation/field_value_emitter.cpp
        compiler/frontend/emit/creation/field_value_emitter.hpp
        compiler/frontend/emit/creation/first_value_emitter.cpp
        compiler/frontend/emit/creation/first_value_emitter.hpp
        compiler/frontend/emit/creation/initializer_list_emitter.cpp
        compiler/frontend/emit/creation/initializer_list_emitter.hpp
        compiler/frontend/emit/expressions/enum_value_emitter.cpp
        compiler/frontend/emit/expressions/enum_value_emitter.hpp
        compiler/frontend/emit/expressions/length_emitter.cpp
        compiler/frontend/emit/expressions/length_emitter.hpp
        compiler/frontend/emit/expressions/moved_value_emitter.cpp
        compiler/frontend/emit/expressions/moved_value_emitter.hpp
        compiler/frontend/emit/expressions/reference_comparison_emitter.cpp
        compiler/frontend/emit/expressions/reference_comparison_emitter.hpp
        compiler/frontend/emit/creation/new_array_emitter.cpp
        compiler/frontend/emit/creation/new_array_emitter.hpp
        compiler/frontend/emit/creation/new_object_emitter.cpp
        compiler/frontend/emit/creation/new_object_emitter.hpp
        compiler/frontend/emit/lifetimes/end_function_emitter.cpp
        compiler/frontend/emit/lifetimes/end_function_emitter.hpp
        compiler/frontend/emit/lifetimes/release_emitter.cpp
        compiler/frontend/emit/lifetimes/release_emitter.hpp
        compiler/frontend/emit/lifetimes/release_function_emitter.cpp
        compiler/frontend/emit/lifetimes/release_function_emitter.hpp
        compiler/frontend/emit/lifetimes/release_rules.cpp
        compiler/frontend/emit/lifetimes/release_rules.hpp
        compiler/frontend/emit/lifetimes/released_value.hpp
        compiler/frontend/emit/lifetimes/final_release_emitter.cpp
        compiler/frontend/emit/lifetimes/final_release_emitter.hpp
        compiler/frontend/emit/lifetimes/scope_tracker.cpp
        compiler/frontend/emit/lifetimes/scope_tracker.hpp
        compiler/frontend/emit/lifetimes/step_function_emitter.cpp
        compiler/frontend/emit/lifetimes/step_function_emitter.hpp
        compiler/frontend/emit/lifetimes/variable_flags.cpp
        compiler/frontend/emit/lifetimes/variable_flags.hpp
        compiler/frontend/emit/module_variable_states.cpp
        compiler/frontend/emit/module_variable_states.hpp
        compiler/frontend/emit/simd/array_calculation_emitter.cpp
        compiler/frontend/emit/simd/array_calculation_emitter.hpp
        compiler/frontend/emit/simd/simd_call_emitter.cpp
        compiler/frontend/emit/simd/simd_call_emitter.hpp
        compiler/frontend/emit/simd/simd_element_emitter.cpp
        compiler/frontend/emit/simd/simd_element_emitter.hpp
        compiler/frontend/emit/simd/simd_list_emitter.cpp
        compiler/frontend/emit/simd/simd_list_emitter.hpp
        compiler/frontend/emit/simd/simd_memory_emitter.cpp
        compiler/frontend/emit/simd/simd_memory_emitter.hpp
        compiler/frontend/emit/places/element_emitter.cpp
        compiler/frontend/emit/places/element_emitter.hpp
        compiler/frontend/emit/places/field_emitter.cpp
        compiler/frontend/emit/places/field_emitter.hpp
        compiler/frontend/emit/places/this_emitter.cpp
        compiler/frontend/emit/places/this_emitter.hpp
        compiler/frontend/emit/program_context.hpp
        compiler/frontend/emit/reference_emitter.cpp
        compiler/frontend/emit/reference_emitter.hpp
        compiler/frontend/emit/statements/foreach_emitter.cpp
        compiler/frontend/emit/statements/foreach_emitter.hpp
        compiler/frontend/emit/zero_values.cpp
        compiler/frontend/emit/zero_values.hpp
        compiler/frontend/emit/expressions/stored_value_emitter.cpp
        compiler/frontend/emit/expressions/stored_value_emitter.hpp
        compiler/frontend/emit/places/variable_emitter.cpp
        compiler/frontend/emit/places/variable_emitter.hpp
        compiler/frontend/emit/statements/exit_emitter.cpp
        compiler/frontend/emit/statements/exit_emitter.hpp
        compiler/frontend/emit/statements/for_emitter.cpp
        compiler/frontend/emit/statements/for_emitter.hpp
        compiler/frontend/emit/statements/if_emitter.cpp
        compiler/frontend/emit/statements/if_emitter.hpp
        compiler/frontend/emit/statements/loop_exit_emitter.cpp
        compiler/frontend/emit/statements/loop_exit_emitter.hpp
        compiler/frontend/emit/statements/return_emitter.cpp
        compiler/frontend/emit/statements/return_emitter.hpp
        compiler/frontend/emit/statements/while_emitter.cpp
        compiler/frontend/emit/statements/while_emitter.hpp
        compiler/frontend/emit/storage_place.hpp
        compiler/frontend/emit/struct_function_emitter.cpp
        compiler/frontend/emit/struct_function_emitter.hpp
        compiler/frontend/parser/parsing/instance_parser.cpp
        compiler/frontend/parser/parsing/instance_parser.hpp
        compiler/frontend/parser/parsing/constant_expression_parser.cpp
        compiler/frontend/parser/parsing/constant_expression_parser.hpp
        compiler/frontend/parser/parsing/enum_parser.cpp
        compiler/frontend/parser/parsing/enum_parser.hpp
        compiler/frontend/parser/scanning/parse_methods.cpp
        compiler/frontend/parser/scanning/parse_methods.hpp
        compiler/frontend/parser/parsing/function_parser.cpp
        compiler/frontend/parser/parsing/function_parser.hpp
        compiler/frontend/parser/parsing/function_value_builder.cpp
        compiler/frontend/parser/parsing/function_value_builder.hpp
        compiler/frontend/meta/definition_pointer.hpp
        compiler/frontend/ast/loop_condition.cpp
        compiler/frontend/ast/loop_condition.hpp
        compiler/frontend/meta/module_statement.cpp
        compiler/frontend/meta/module_statement.hpp
        compiler/frontend/meta/type_expression.cpp
        compiler/frontend/meta/type_expression.hpp
        compiler/frontend/parser/parsing/expression_parser.cpp
        compiler/frontend/parser/parsing/expression_parser.hpp
        compiler/frontend/lang/symbol_utils.cpp
        compiler/frontend/lang/symbol_utils.hpp
        compiler/frontend/meta/chosen_function.hpp
        compiler/frontend/meta/function_kind.hpp
        compiler/frontend/meta/constant_evaluator.cpp
        compiler/frontend/meta/constant_evaluator.hpp
        compiler/frontend/meta/instance_origin.hpp
        compiler/frontend/meta/instance_queue.hpp
        compiler/frontend/meta/source_position.hpp
        compiler/frontend/meta/source_range.hpp
        compiler/frontend/meta/operation_types.hpp
        compiler/frontend/meta/simd_call_types.hpp
        compiler/frontend/meta/simd_elements.hpp
        compiler/frontend/meta/simd_function.hpp
        compiler/frontend/meta/simd_function_table.cpp
        compiler/frontend/meta/simd_function_table.hpp
        compiler/frontend/meta/simd_rules.cpp
        compiler/frontend/meta/simd_rules.hpp
        compiler/frontend/meta/simd_type.cpp
        compiler/frontend/meta/simd_type.hpp
        compiler/frontend/meta/type_checker.cpp
        compiler/frontend/meta/type_checker.hpp
        compiler/frontend/meta/type_error.cpp
        compiler/frontend/meta/type_error.hpp
        compiler/frontend/parser/parsing/token_utils.cpp
        compiler/frontend/parser/parsing/token_utils.hpp
        compiler/frontend/meta/value_converter.cpp
        compiler/frontend/meta/value_converter.hpp
        compiler/frontend/meta/variable_definition.cpp
        compiler/frontend/meta/variable_definition.hpp
        compiler/frontend/parser/parsing/conditional_parser.cpp
        compiler/frontend/parser/parsing/conditional_parser.hpp
        compiler/frontend/parser/parsing/body_parser.cpp
        compiler/frontend/parser/parsing/body_parser.hpp
        compiler/frontend/parser/parsing/block_scope.cpp
        compiler/frontend/parser/parsing/block_scope.hpp
        compiler/frontend/parser/parsing/host_type.hpp
        compiler/frontend/parser/parsing/found_variable.cpp
        compiler/frontend/parser/parsing/found_variable.hpp
        compiler/frontend/parser/parsing/lambda_parser.cpp
        compiler/frontend/parser/parsing/lambda_parser.hpp
        compiler/frontend/parser/parsing/loop_parser.cpp
        compiler/frontend/parser/parsing/loop_parser.hpp
        compiler/frontend/parser/scanning/parsed_ranges.cpp
        compiler/frontend/parser/scanning/parsed_ranges.hpp
        compiler/frontend/parser/scanning/range_scanner.cpp
        compiler/frontend/parser/scanning/range_scanner.hpp
        compiler/frontend/parser/parsing/definition_parser.cpp
        compiler/frontend/parser/parsing/definition_parser.hpp
        compiler/frontend/parser/parsing/error_marker.cpp
        compiler/frontend/parser/parsing/error_marker.hpp
        compiler/frontend/optimize/added_constants.cpp
        compiler/frontend/optimize/added_constants.hpp
        compiler/frontend/optimize/branches/block_joiner.cpp
        compiler/frontend/optimize/branches/block_joiner.hpp
        compiler/frontend/optimize/branches/incoming_targets.hpp
        compiler/frontend/optimize/branches/jump_shortener.cpp
        compiler/frontend/optimize/branches/jump_shortener.hpp
        compiler/frontend/optimize/branches/known_branch_remover.cpp
        compiler/frontend/optimize/branches/known_branch_remover.hpp
        compiler/frontend/optimize/branches/select_maker.cpp
        compiler/frontend/optimize/branches/select_maker.hpp
        compiler/frontend/optimize/branches/unreachable_block_remover.cpp
        compiler/frontend/optimize/branches/unreachable_block_remover.hpp
        compiler/frontend/optimize/bytecode_optimizer.cpp
        compiler/frontend/optimize/bytecode_optimizer.hpp
        compiler/frontend/optimize/calls/call_order.cpp
        compiler/frontend/optimize/calls/call_order.hpp
        compiler/frontend/optimize/calls/call_replacer.cpp
        compiler/frontend/optimize/calls/call_replacer.hpp
        compiler/frontend/optimize/calls/code_room.hpp
        compiler/frontend/optimize/calls/remaining_macro_call.hpp
        compiler/frontend/optimize/function_references.hpp
        compiler/frontend/optimize/function_rewriter.cpp
        compiler/frontend/optimize/function_rewriter.hpp
        compiler/frontend/optimize/instruction_effects.hpp
        compiler/frontend/optimize/instruction_removals.cpp
        compiler/frontend/optimize/instruction_removals.hpp
        compiler/frontend/optimize/integer_bits.hpp
        compiler/frontend/optimize/joined_comparison.hpp
        compiler/frontend/optimize/loops/address_steps.cpp
        compiler/frontend/optimize/loops/address_steps.hpp
        compiler/frontend/optimize/loops/calculation_mover.cpp
        compiler/frontend/optimize/loops/calculation_mover.hpp
        compiler/frontend/optimize/loops/counted_check_remover.cpp
        compiler/frontend/optimize/loops/counted_check_remover.hpp
        compiler/frontend/optimize/loops/counted_loops.cpp
        compiler/frontend/optimize/loops/counted_loops.hpp
        compiler/frontend/optimize/loops/index_ranges.cpp
        compiler/frontend/optimize/loops/index_ranges.hpp
        compiler/frontend/optimize/loops/loop_check_mover.cpp
        compiler/frontend/optimize/loops/loop_check_mover.hpp
        compiler/frontend/optimize/loops/loop_structure.cpp
        compiler/frontend/optimize/loops/loop_structure.hpp
        compiler/frontend/optimize/loops/loop_swapper.cpp
        compiler/frontend/optimize/loops/loop_swapper.hpp
        compiler/frontend/optimize/loops/loop_unroller.cpp
        compiler/frontend/optimize/loops/loop_unroller.hpp
        compiler/frontend/optimize/loops/round_copier.cpp
        compiler/frontend/optimize/loops/round_copier.hpp
        compiler/frontend/optimize/loops/round_joiner.cpp
        compiler/frontend/optimize/loops/round_joiner.hpp
        compiler/frontend/optimize/loops/swappable_loops.cpp
        compiler/frontend/optimize/loops/swappable_loops.hpp
        compiler/frontend/optimize/memory_places.cpp
        compiler/frontend/optimize/memory_places.hpp
        compiler/frontend/optimize/register_definitions.cpp
        compiler/frontend/optimize/register_definitions.hpp
        compiler/frontend/optimize/register_replacements.cpp
        compiler/frontend/optimize/register_replacements.hpp
        compiler/frontend/optimize/repeated/calculation_reuser.cpp
        compiler/frontend/optimize/repeated/calculation_reuser.hpp
        compiler/frontend/optimize/repeated/compared_check_remover.cpp
        compiler/frontend/optimize/repeated/compared_check_remover.hpp
        compiler/frontend/optimize/repeated/equal_instructions.cpp
        compiler/frontend/optimize/repeated/equal_instructions.hpp
        compiler/frontend/optimize/repeated/known_check_remover.cpp
        compiler/frontend/optimize/repeated/known_check_remover.hpp
        compiler/frontend/optimize/repeated/load_reuser.cpp
        compiler/frontend/optimize/repeated/load_reuser.hpp
        compiler/frontend/optimize/repeated/repeated_check_remover.cpp
        compiler/frontend/optimize/repeated/repeated_check_remover.hpp
        compiler/frontend/optimize/repeated/repetition_remover.cpp
        compiler/frontend/optimize/repeated/repetition_remover.hpp
        compiler/frontend/optimize/texts/text_count_remover.cpp
        compiler/frontend/optimize/texts/text_count_remover.hpp
        compiler/frontend/optimize/unused/exchanged_types.cpp
        compiler/frontend/optimize/unused/exchanged_types.hpp
        compiler/frontend/optimize/unused/needed_parts.cpp
        compiler/frontend/optimize/unused/needed_parts.hpp
        compiler/frontend/optimize/unused/overwritten_store_remover.cpp
        compiler/frontend/optimize/unused/overwritten_store_remover.hpp
        compiler/frontend/optimize/unused/read_places.cpp
        compiler/frontend/optimize/unused/read_places.hpp
        compiler/frontend/optimize/unused/unused_code_remover.cpp
        compiler/frontend/optimize/unused/unused_code_remover.hpp
        compiler/frontend/optimize/unused/unused_data_remover.cpp
        compiler/frontend/optimize/unused/unused_data_remover.hpp
        compiler/frontend/optimize/unused/unused_function_remover.cpp
        compiler/frontend/optimize/unused/unused_function_remover.hpp
        compiler/frontend/optimize/unused/unused_slot_remover.cpp
        compiler/frontend/optimize/unused/unused_slot_remover.hpp
        compiler/frontend/optimize/unused/unused_variable_remover.cpp
        compiler/frontend/optimize/unused/unused_variable_remover.hpp
        compiler/frontend/optimize/values/address_simplifier.cpp
        compiler/frontend/optimize/values/address_simplifier.hpp
        compiler/frontend/optimize/values/constant_calculator.cpp
        compiler/frontend/optimize/values/constant_calculator.hpp
        compiler/frontend/optimize/values/known_call_simplifier.cpp
        compiler/frontend/optimize/values/known_call_simplifier.hpp
        compiler/frontend/optimize/values/neutral_operand_remover.cpp
        compiler/frontend/optimize/values/neutral_operand_remover.hpp
        compiler/frontend/optimize/values/power_of_two_simplifier.cpp
        compiler/frontend/optimize/values/power_of_two_simplifier.hpp
        compiler/frontend/optimize/values/select_simplifier.cpp
        compiler/frontend/optimize/values/select_simplifier.hpp
        compiler/frontend/optimize/values/value_context.cpp
        compiler/frontend/optimize/values/value_context.hpp
        compiler/frontend/optimize/values/simd_simplifier.cpp
        compiler/frontend/optimize/values/simd_simplifier.hpp
        compiler/frontend/optimize/values/value_simplifier.cpp
        compiler/frontend/optimize/values/value_simplifier.hpp
        compiler/frontend/optimize/variables/copied_parts.cpp
        compiler/frontend/optimize/variables/copied_parts.hpp
        compiler/frontend/optimize/variables/copy_divider.cpp
        compiler/frontend/optimize/variables/copy_divider.hpp
        compiler/frontend/optimize/variables/divided_slot.cpp
        compiler/frontend/optimize/variables/divided_slot.hpp
        compiler/frontend/optimize/variables/joined_parts.cpp
        compiler/frontend/optimize/variables/joined_parts.hpp
        compiler/frontend/optimize/variables/slot_places.cpp
        compiler/frontend/optimize/variables/slot_places.hpp
        compiler/frontend/optimize/variables/slot_remover.cpp
        compiler/frontend/optimize/variables/slot_remover.hpp
        compiler/frontend/optimize/variables/slot_uses.cpp
        compiler/frontend/optimize/variables/slot_uses.hpp
        compiler/frontend/lexer/language_token.hpp
        compiler/frontend/lexer/token_kind.hpp
)

SET( LIB_SHADE_RUNTIME
        runtime/array.hpp
        runtime/error_texts.cpp
        runtime/error_texts.hpp
        runtime/function.hpp
        runtime/function_call.cpp
        runtime/function_call.hpp
        runtime/host/array_bounds.cpp
        runtime/host/array_bounds.hpp
        runtime/host/function_creator.cpp
        runtime/host/function_creator.hpp
        runtime/host/host_array_type.cpp
        runtime/host/host_array_type.hpp
        runtime/host/host_call_guard.cpp
        runtime/host/host_call_guard.hpp
        runtime/host/host_data_list.cpp
        runtime/host/host_data_list.hpp
        runtime/host/host_declaration.hpp
        runtime/host/host_enum.hpp
        runtime/host/host_function.hpp
        runtime/host/host_function_list.cpp
        runtime/host/host_function_list.hpp
        runtime/host/host_function_maker.hpp
        runtime/host/host_function_object.hpp
        runtime/host/host_function_object_list.cpp
        runtime/host/host_function_object_list.hpp
        runtime/host/host_invocation.hpp
        runtime/host/host_struct.hpp
        runtime/host/host_type.hpp
        runtime/host/host_type_description.hpp
        runtime/host/host_type_list.cpp
        runtime/host/host_type_list.hpp
        runtime/host/host_value_calls.cpp
        runtime/host/host_value_calls.hpp
        runtime/host/null_reference.cpp
        runtime/host/null_reference.hpp
        runtime/host/object_creator.cpp
        runtime/host/object_creator.hpp
        runtime/host/struct_registration.hpp
        runtime/host/type_name.hpp
        runtime/host/value_release.cpp
        runtime/host/value_release.hpp
        runtime/libraries/c_function_finder.cpp
        runtime/libraries/c_function_finder.hpp
        runtime/libraries/library_finder.cpp
        runtime/libraries/library_finder.hpp
        runtime/libraries/shared_library.hpp
        runtime/load_error.hpp
        runtime/memory/block_header.hpp
        runtime/memory/block_list.cpp
        runtime/memory/block_list.hpp
        runtime/memory/memory_functions.cpp
        runtime/memory/memory_functions.hpp
        runtime/memory/memory_manager.cpp
        runtime/memory/memory_manager.hpp
        runtime/memory/memory_origin.hpp
        runtime/memory/memory_usage.hpp
        runtime/memory/release_list.cpp
        runtime/memory/release_list.hpp
        runtime/memory/watch_list.cpp
        runtime/memory/watch_list.hpp
        runtime/owned_array.hpp
        runtime/owned_function.hpp
        runtime/owned_reference.hpp
        runtime/program_exit.hpp
        runtime/program_checker.cpp
        runtime/program_checker.hpp
        runtime/program_state.hpp
        runtime/program_test.hpp
        runtime/reference.hpp
        runtime/text/stored_string.hpp
        runtime/text/text_comparison.cpp
        runtime/text/text_comparison.hpp
        runtime/text/text_creator.cpp
        runtime/text/text_creator.hpp
        runtime/text/text_functions.cpp
        runtime/text/text_functions.hpp
        runtime/runtime.cpp
        runtime/runtime.hpp
        runtime/runtime_error.cpp
        runtime/runtime_error.hpp
        runtime/runtime_string.cpp
        runtime/runtime_string.hpp
        runtime/source_place.hpp
        runtime/standard_output.hpp
        runtime/thread_stack.hpp
        runtime/value.hpp)

#the runtime has a folder for each operating system, and only the one of this build is used
if (APPLE)
    list(APPEND LIB_SHADE_RUNTIME runtime/platform/macos/shared_library.cpp runtime/platform/macos/standard_output.cpp runtime/platform/macos/thread_stack.cpp runtime/platform/macos/type_name.cpp)
elseif (WIN32)
    list(APPEND LIB_SHADE_RUNTIME runtime/platform/windows/shared_library.cpp runtime/platform/windows/standard_output.cpp runtime/platform/windows/thread_stack.cpp runtime/platform/windows/type_name.cpp)
else ()
    message(FATAL_ERROR "The runtime does not support this operating system.")
endif ()

#the machine layer has a folder for each processor, and only the one of this build is used
if (CMAKE_OSX_ARCHITECTURES)
    set(SHADE_PROCESSOR ${CMAKE_OSX_ARCHITECTURES})
else ()
    set(SHADE_PROCESSOR ${CMAKE_SYSTEM_PROCESSOR})
endif ()

if (SHADE_PROCESSOR MATCHES "^(arm64|ARM64|aarch64)$")
    set(MACHINE_FOLDER compiler/backend/targets/native/machine/arm64)
elseif (SHADE_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(MACHINE_FOLDER compiler/backend/targets/native/machine/x64)
else ()
    message(FATAL_ERROR "There is no machine layer for the processor ${SHADE_PROCESSOR}.")
endif ()

SET( LIB_SHADE_BACKEND
        compiler/backend/backend_exception.hpp
        compiler/backend/targets/native/call_positions.cpp
        compiler/backend/targets/native/call_positions.hpp
        compiler/backend/execution_error.hpp
        compiler/backend/execution_result.hpp
        compiler/backend/external_target.hpp
        compiler/backend/targets/native/function_origin.hpp
        compiler/backend/targets/native/leave_reason.hpp
        compiler/backend/targets/native/lowering/argument_copier.cpp
        compiler/backend/targets/native/lowering/argument_copier.hpp
        compiler/backend/targets/native/lowering/block_end_lowering.cpp
        compiler/backend/targets/native/lowering/block_end_lowering.hpp
        compiler/backend/targets/native/lowering/c_call_lowering.cpp
        compiler/backend/targets/native/lowering/c_call_lowering.hpp
        compiler/backend/targets/native/lowering/call_lowering.cpp
        compiler/backend/targets/native/lowering/call_lowering.hpp
        compiler/backend/targets/native/lowering/call_slot_sizes.cpp
        compiler/backend/targets/native/lowering/call_slot_sizes.hpp
        compiler/backend/targets/native/lowering/check_lowering.cpp
        compiler/backend/targets/native/lowering/check_lowering.hpp
        compiler/backend/targets/native/lowering/comparison_lowering.cpp
        compiler/backend/targets/native/lowering/comparison_lowering.hpp
        compiler/backend/targets/native/lowering/constant_lowering.cpp
        compiler/backend/targets/native/lowering/constant_lowering.hpp
        compiler/backend/targets/native/lowering/conversion_lowering.cpp
        compiler/backend/targets/native/lowering/conversion_lowering.hpp
        compiler/backend/targets/native/lowering/entry_lowering.cpp
        compiler/backend/targets/native/lowering/entry_lowering.hpp
        compiler/backend/targets/native/lowering/failure_exits.cpp
        compiler/backend/targets/native/lowering/failure_exits.hpp
        compiler/backend/targets/native/lowering/float_lowering.cpp
        compiler/backend/targets/native/lowering/float_lowering.hpp
        compiler/backend/targets/native/lowering/function_lowering.cpp
        compiler/backend/targets/native/lowering/function_lowering.hpp
        compiler/backend/targets/native/lowering/host_call_adapter.cpp
        compiler/backend/targets/native/lowering/host_call_adapter.hpp
        compiler/backend/targets/native/lowering/host_call_lowering.cpp
        compiler/backend/targets/native/lowering/host_call_lowering.hpp
        compiler/backend/targets/native/lowering/instruction_lowering.cpp
        compiler/backend/targets/native/lowering/instruction_lowering.hpp
        compiler/backend/targets/native/lowering/integer_lowering.cpp
        compiler/backend/targets/native/lowering/integer_lowering.hpp
        compiler/backend/targets/native/lowering/known_values.cpp
        compiler/backend/targets/native/lowering/known_values.hpp
        compiler/backend/targets/native/lowering/lowering_context.cpp
        compiler/backend/targets/native/lowering/lowering_context.hpp
        compiler/backend/targets/native/lowering/memory_lowering.cpp
        compiler/backend/targets/native/lowering/memory_lowering.hpp
        compiler/backend/targets/native/lowering/memory_parts.cpp
        compiler/backend/targets/native/lowering/memory_parts.hpp
        compiler/backend/targets/native/lowering/parameter_passing.cpp
        compiler/backend/targets/native/lowering/parameter_passing.hpp
        compiler/backend/targets/native/lowering/program_lowering_context.hpp
        compiler/backend/targets/native/lowering/register_pool.cpp
        compiler/backend/targets/native/lowering/register_pool.hpp
        compiler/backend/targets/native/lowering/register_types.hpp
        compiler/backend/targets/native/lowering/register_uses.cpp
        compiler/backend/targets/native/lowering/register_uses.hpp
        compiler/backend/targets/native/lowering/runtime_call_adapter.cpp
        compiler/backend/targets/native/lowering/runtime_call_adapter.hpp
        compiler/backend/targets/native/lowering/runtime_call_lowering.cpp
        compiler/backend/targets/native/lowering/runtime_call_lowering.hpp
        compiler/backend/targets/native/lowering/select_lowering.cpp
        compiler/backend/targets/native/lowering/select_lowering.hpp
        compiler/backend/targets/native/lowering/simd_lowering.cpp
        compiler/backend/targets/native/lowering/simd_lowering.hpp
        compiler/backend/targets/native/machine/c_call_operations.cpp
        compiler/backend/targets/native/machine/c_call_operations.hpp
        compiler/backend/targets/native/machine/c_call_signature.hpp
        compiler/backend/targets/native/machine/c_call_slot_sizes.hpp
        compiler/backend/targets/native/machine/c_struct_operations.cpp
        compiler/backend/targets/native/machine/c_struct_operations.hpp
        compiler/backend/targets/native/machine/code_memory.hpp
        compiler/backend/targets/native/machine/comparison_kind.hpp
        compiler/backend/targets/native/machine/comparison_operations.hpp
        compiler/backend/targets/native/machine/control_operations.hpp
        compiler/backend/targets/native/machine/conversion_operations.hpp
        compiler/backend/targets/native/machine/executable_code.cpp
        compiler/backend/targets/native/machine/executable_code.hpp
        compiler/backend/targets/native/machine/execution_state.hpp
        compiler/backend/targets/native/machine/float_operations.cpp
        compiler/backend/targets/native/machine/float_operations.hpp
        compiler/backend/targets/native/machine/function_operations.cpp
        compiler/backend/targets/native/machine/function_operations.hpp
        compiler/backend/targets/native/machine/integer_operations.hpp
        compiler/backend/targets/native/machine/large_frame_operations.hpp
        compiler/backend/targets/native/machine/machine_code.cpp
        compiler/backend/targets/native/machine/machine_code.hpp
        compiler/backend/targets/native/machine/machine_constant.hpp
        compiler/backend/targets/native/machine/machine_function.hpp
        compiler/backend/targets/native/machine/machine_label.hpp
        compiler/backend/targets/native/machine/machine_register.hpp
        compiler/backend/targets/native/machine/machine_signature.hpp
        compiler/backend/targets/native/machine/machine_slot.hpp
        compiler/backend/targets/native/machine/machine_state.cpp
        compiler/backend/targets/native/machine/machine_state.hpp
        compiler/backend/targets/native/machine/machine_type.hpp
        compiler/backend/targets/native/machine/processor_features.hpp
        compiler/backend/targets/native/machine/processor_registers.hpp
        compiler/backend/targets/native/machine/program_entry.hpp
        compiler/backend/targets/native/machine/shared_slot.hpp
        compiler/backend/targets/native/machine/shuffle_pattern.cpp
        compiler/backend/targets/native/machine/shuffle_pattern.hpp
        compiler/backend/targets/native/machine/simd_element.hpp
        compiler/backend/targets/native/machine/simd_operations.cpp
        compiler/backend/targets/native/machine/simd_operations.hpp
        compiler/backend/targets/native/machine/simd_preparation.hpp
        compiler/backend/targets/native/machine/stack_check.hpp
        compiler/backend/targets/native/machine/stack_check_operations.hpp
        compiler/backend/targets/native/machine/type_ids.hpp
        compiler/backend/targets/native/machine/value_operations.cpp
        compiler/backend/targets/native/machine/value_operations.hpp
        compiler/backend/targets/native/machine/value_selection.hpp
        compiler/backend/targets/native/machine/vector_constants.cpp
        compiler/backend/targets/native/machine/vector_constants.hpp
        compiler/backend/targets/native/machine_code_generator.cpp
        compiler/backend/targets/native/machine_code_generator.hpp
        compiler/backend/targets/native/machine_program.cpp
        compiler/backend/targets/native/machine_program.hpp
        compiler/backend/program_memory.cpp
        compiler/backend/program_memory.hpp
        compiler/backend/runtime_function_table.hpp
        ${MACHINE_FOLDER}/c_call_operations.cpp
        ${MACHINE_FOLDER}/comparison_operations.cpp
        ${MACHINE_FOLDER}/control_operations.cpp
        ${MACHINE_FOLDER}/conversion_operations.cpp
        ${MACHINE_FOLDER}/float_operations.cpp
        ${MACHINE_FOLDER}/function_operations.cpp
        ${MACHINE_FOLDER}/integer_operations.cpp
        ${MACHINE_FOLDER}/large_frame_operations.cpp
        ${MACHINE_FOLDER}/processor_features.cpp
        ${MACHINE_FOLDER}/processor_registers.cpp
        ${MACHINE_FOLDER}/program_entry.cpp
        ${MACHINE_FOLDER}/simd_operations.cpp
        ${MACHINE_FOLDER}/simd_preparation.cpp
        ${MACHINE_FOLDER}/simd_shuffle.cpp
        ${MACHINE_FOLDER}/simd_shuffle.hpp
        ${MACHINE_FOLDER}/stack_check_operations.cpp
        ${MACHINE_FOLDER}/value_operations.cpp
)

#operations that take several steps on x64
if (MACHINE_FOLDER STREQUAL compiler/backend/targets/native/machine/x64)
    list(APPEND LIB_SHADE_BACKEND
            compiler/backend/targets/native/machine/x64/c_struct_passing.cpp
            compiler/backend/targets/native/machine/x64/c_struct_passing.hpp
            compiler/backend/targets/native/machine/x64/constant_operand.cpp
            compiler/backend/targets/native/machine/x64/constant_operand.hpp
            compiler/backend/targets/native/machine/x64/element_instructions.hpp
            compiler/backend/targets/native/machine/x64/float_instruction_set.cpp
            compiler/backend/targets/native/machine/x64/float_instruction_set.hpp
            compiler/backend/targets/native/machine/x64/float_selection.cpp
            compiler/backend/targets/native/machine/x64/float_selection.hpp
            compiler/backend/targets/native/machine/x64/float_to_integer.cpp
            compiler/backend/targets/native/machine/x64/float_to_integer.hpp
            compiler/backend/targets/native/machine/x64/signed_division.cpp
            compiler/backend/targets/native/machine/x64/signed_division.hpp
            compiler/backend/targets/native/machine/x64/simd_sum.cpp
            compiler/backend/targets/native/machine/x64/simd_sum.hpp
            compiler/backend/targets/native/machine/x64/simd_to_float.cpp
            compiler/backend/targets/native/machine/x64/simd_to_float.hpp
            compiler/backend/targets/native/machine/x64/simd_to_integer.cpp
            compiler/backend/targets/native/machine/x64/simd_to_integer.hpp
            compiler/backend/targets/native/machine/x64/unaligned_copy_pass.cpp
            compiler/backend/targets/native/machine/x64/unaligned_copy_pass.hpp
            compiler/backend/targets/native/machine/x64/unsigned_to_float.cpp
            compiler/backend/targets/native/machine/x64/unsigned_to_float.hpp
            compiler/backend/targets/native/machine/x64/upper_half_pass.cpp
            compiler/backend/targets/native/machine/x64/upper_half_pass.hpp)
else ()
    list(APPEND LIB_SHADE_BACKEND
            compiler/backend/targets/native/machine/arm64/c_call_layout.cpp
            compiler/backend/targets/native/machine/arm64/c_call_layout.hpp
            compiler/backend/targets/native/machine/arm64/c_struct_passing.cpp
            compiler/backend/targets/native/machine/arm64/c_struct_passing.hpp
            compiler/backend/targets/native/machine/arm64/constant_operand.cpp
            compiler/backend/targets/native/machine/arm64/constant_operand.hpp
            compiler/backend/targets/native/machine/arm64/far_memory_pass.cpp
            compiler/backend/targets/native/machine/arm64/far_memory_pass.hpp
            compiler/backend/targets/native/machine/arm64/register_pair.hpp
            compiler/backend/targets/native/machine/arm64/stack_parameter_pass.cpp
            compiler/backend/targets/native/machine/arm64/stack_parameter_pass.hpp
            compiler/backend/targets/native/machine/arm64/vector_elements.cpp
            compiler/backend/targets/native/machine/arm64/vector_elements.hpp)
endif ()

set(ASMJIT_STATIC ON)
set(ASMJIT_NO_FOREIGN ON)
set(ASMJIT_NO_UJIT ON)
add_subdirectory(vendor/asmjit EXCLUDE_FROM_ALL SYSTEM)

add_library(lib_shade_shared OBJECT ${LIB_SHADE_SHARED})
target_include_directories(lib_shade_shared PUBLIC ${PROJECT_SOURCE_DIR})
#the version of `project` is the only one. The code gets it from shared/toolset_version.hpp
target_compile_definitions(lib_shade_shared PRIVATE SHADE_VERSION_FIRST=${shade_VERSION_MAJOR} SHADE_VERSION_SECOND=${shade_VERSION_MINOR} SHADE_VERSION_THIRD=${shade_VERSION_PATCH})

add_library(lib_shade_compiler OBJECT ${LIB_SHADE_COMPILER})
target_include_directories(lib_shade_compiler PUBLIC ${PROJECT_SOURCE_DIR})

add_library(lib_shade_backend OBJECT ${LIB_SHADE_BACKEND})
target_include_directories(lib_shade_backend PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(lib_shade_backend PRIVATE asmjit::asmjit)

add_library(lib_shade_runtime OBJECT ${LIB_SHADE_RUNTIME})
target_include_directories(lib_shade_runtime PUBLIC ${PROJECT_SOURCE_DIR})

#everything that a host needs to load and run bytecode. Programs link this library and never its parts
add_library(shade_runtime STATIC)
target_include_directories(shade_runtime PUBLIC ${PROJECT_SOURCE_DIR})
target_compile_features(shade_runtime PUBLIC cxx_std_26)
target_link_libraries(shade_runtime PRIVATE lib_shade_runtime lib_shade_backend lib_shade_shared asmjit::asmjit)

#not built in the folder `lib/std` of the build, because `shade_lib` empties that one
add_subdirectory(lib/std/native shade_std)

#what `shade` and `shade-run` share. It uses the runtime, so it is not a part of `lib_shade_shared`
add_library(lib_shade_shared_runtime OBJECT shared/runtime/command_exit_code.hpp shared/runtime/command_path.hpp shared/runtime/embedded_program.hpp shared/runtime/executable_path.hpp shared/runtime/program_runner.cpp shared/runtime/program_runner.hpp shared/runtime/runtime_command.cpp shared/runtime/runtime_command.hpp)
target_include_directories(lib_shade_shared_runtime PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(lib_shade_shared_runtime PUBLIC shade_std)

if (APPLE)
    target_sources(lib_shade_shared_runtime PRIVATE shared/runtime/platform/macos/embedded_program.cpp shared/runtime/platform/macos/executable_path.cpp)
elseif (WIN32)
    target_sources(lib_shade_shared_runtime PRIVATE shared/runtime/platform/windows/embedded_program.cpp shared/runtime/platform/windows/executable_path.cpp)
    target_link_libraries(lib_shade_shared_runtime PUBLIC imagehlp)
endif ()

add_library(lib_shade_command OBJECT cli/argument_parser.cpp cli/argument_parser.hpp cli/command.cpp cli/command.hpp cli/command_arguments.hpp cli/command_folder.cpp cli/command_folder.hpp cli/dump_writer.cpp cli/dump_writer.hpp cli/executable_builder.cpp cli/executable_builder.hpp cli/file_compiler.cpp cli/file_compiler.hpp cli/temporary_folder.cpp cli/temporary_folder.hpp cli/testing/source_lines.cpp cli/testing/source_lines.hpp cli/testing/test_command.cpp cli/testing/test_command.hpp cli/testing/test_finder.cpp cli/testing/test_finder.hpp cli/testing/test_report.cpp cli/testing/test_report.hpp cli/testing/test_result.hpp cli/testing/test_runner.cpp cli/testing/test_runner.hpp)
target_include_directories(lib_shade_command PUBLIC ${PROJECT_SOURCE_DIR})

add_executable(shade-run shared/runtime/main.cpp)
target_include_directories(shade-run PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(shade-run PRIVATE lib_shade_shared_runtime shade_runtime)

add_executable (shade cli/main.cpp)
target_include_directories(shade PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(shade PRIVATE lib_shade_command lib_shade_compiler lib_shade_shared_runtime shade_runtime)
#`--compile` copies it from the folder of the command
add_dependencies(shade shade-run)

#the language server only needs the frontend. See /docs/integrations/lsp.md
add_library(lib_shade_lsp OBJECT
        integrations/lsp/declaration_text.cpp
        integrations/lsp/declaration_text.hpp
        integrations/lsp/definition_finder.cpp
        integrations/lsp/definition_finder.hpp
        integrations/lsp/document_uri.cpp
        integrations/lsp/document_uri.hpp
        integrations/lsp/editor_cursor.hpp
        integrations/lsp/editor_types.hpp
        integrations/lsp/features/completion_list.cpp
        integrations/lsp/features/completion_list.hpp
        integrations/lsp/features/definition_lookup.cpp
        integrations/lsp/features/definition_lookup.hpp
        integrations/lsp/features/diagnostic_reporter.cpp
        integrations/lsp/features/diagnostic_reporter.hpp
        integrations/lsp/features/document_outline.cpp
        integrations/lsp/features/document_outline.hpp
        integrations/lsp/features/hover_text.cpp
        integrations/lsp/features/hover_text.hpp
        integrations/lsp/features/signature_help.cpp
        integrations/lsp/features/signature_help.hpp
        integrations/lsp/language_server.cpp
        integrations/lsp/language_server.hpp
        integrations/lsp/message_connection.cpp
        integrations/lsp/message_connection.hpp
        integrations/lsp/message_queue.cpp
        integrations/lsp/message_queue.hpp
        integrations/lsp/name_reader.cpp
        integrations/lsp/name_reader.hpp
        integrations/lsp/open_documents.cpp
        integrations/lsp/open_documents.hpp
        integrations/lsp/program_analysis.cpp
        integrations/lsp/program_analysis.hpp
        integrations/lsp/program_list.cpp
        integrations/lsp/program_list.hpp
        integrations/lsp/protocol_conversion.cpp
        integrations/lsp/protocol_conversion.hpp
        integrations/lsp/source_text.cpp
        integrations/lsp/source_text.hpp
        vendor/nlohmann/json.hpp)
target_include_directories(lib_shade_lsp PUBLIC ${PROJECT_SOURCE_DIR})

add_executable(shade-lsp integrations/lsp/main.cpp integrations/lsp/standard_input.hpp)
target_include_directories(shade-lsp PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(shade-lsp PRIVATE lib_shade_lsp lib_shade_compiler lib_shade_shared)

if (APPLE)
    target_sources(shade-lsp PRIVATE integrations/lsp/platform/macos/standard_input.cpp runtime/platform/macos/standard_output.cpp shared/runtime/platform/macos/executable_path.cpp)
elseif (WIN32)
    target_sources(shade-lsp PRIVATE integrations/lsp/platform/windows/standard_input.cpp runtime/platform/windows/standard_output.cpp shared/runtime/platform/windows/executable_path.cpp)
endif ()

#the standard library and the bindings for C libraries, in the lib folder of `shade` and `shade-lsp`. Both folders are emptied first, so that a file that was removed cannot be imported any longer
add_custom_target(shade_lib
        COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:shade>/lib/std
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/lib/std/shade $<TARGET_FILE_DIR:shade>/lib/std
        COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:shade>/lib/vendor
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/lib/vendor $<TARGET_FILE_DIR:shade>/lib/vendor
        COMMENT "Copying the standard library and the bindings for C libraries"
        VERBATIM)
add_dependencies(shade shade_lib)
add_dependencies(shade-lsp shade_lib)

#another project that adds this one only needs the programs and the library
if (NOT PROJECT_IS_TOP_LEVEL)
    return()
endif ()

add_subdirectory(vendor/googletest)
#it uses the folder `lib` by default, which is only for libraries in Shade
set_target_properties(gtest gtest_main gmock gmock_main PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/vendor/googletest
        LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/vendor/googletest
        COMPILE_PDB_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/vendor/googletest)
enable_testing()

#C functions that the tests call, both directly and as a library that the runtime loads
add_library(shade_test_library SHARED tests/c_library/test_library.c tests/c_library/test_library.h)
target_compile_definitions(shade_test_library PRIVATE SHADE_BUILD_TEST_LIBRARY)
set_target_properties(shade_test_library PROPERTIES PREFIX "")

#only optimized code depends on whether the caller has extended a small integer
if (NOT MSVC)
    target_compile_options(shade_test_library PRIVATE -O2)
endif ()

#a host of its own, to show that `shade_runtime` contains everything that it needs
add_executable(shade_test_host tests/runtime/host_program/main.cpp)
target_link_libraries(shade_test_host PRIVATE shade_runtime)

add_executable(tests tests/lang/namespace_tests.cpp
        tests/standard_library/calendar_tests.cpp
        tests/standard_library/console_tests.cpp
        tests/standard_library/crypto_tests.cpp
        tests/standard_library/date_time_text_tests.cpp
        tests/standard_library/file_tests.cpp
        tests/standard_library/filesystem_tests.cpp
        tests/standard_library/hashing_tests.cpp
        tests/standard_library/linear_tests.cpp
        tests/standard_library/math_tests.cpp
        tests/standard_library/result_tests.cpp
        tests/standard_library/set_tests.cpp
        tests/standard_library/standard_library_tests.cpp
        tests/standard_library/standard_program.hpp
        tests/standard_library/system_errors_tests.cpp
        tests/standard_library/testing_tests.cpp
        tests/standard_library/time_tests.cpp
        tests/source/source_finder_tests.cpp
        tests/source/source_loader_tests.cpp
        tests/source/source_table_tests.cpp
        tests/bytecode/bytecode_size_tests.cpp
        tests/optimize/added_constants_tests.cpp
        tests/optimize/branches/block_joiner_tests.cpp
        tests/optimize/branches/jump_shortener_tests.cpp
        tests/optimize/branches/known_branch_remover_tests.cpp
        tests/optimize/branches/select_maker_tests.cpp
        tests/optimize/branches/unreachable_block_remover_tests.cpp
        tests/optimize/bytecode_optimizer_tests.cpp
        tests/optimize/calls/call_order_tests.cpp
        tests/optimize/calls/call_replacer_tests.cpp
        tests/optimize/function_rewriter_tests.cpp
        tests/optimize/instruction_removals_tests.cpp
        tests/optimize/loops/address_steps_tests.cpp
        tests/optimize/loops/built_loop.hpp
        tests/optimize/loops/calculation_mover_tests.cpp
        tests/optimize/loops/counted_check_remover_tests.cpp
        tests/optimize/loops/counted_loops_tests.cpp
        tests/optimize/loops/loop_check_mover_tests.cpp
        tests/optimize/loops/loop_structure_tests.cpp
        tests/optimize/loops/loop_swapper_tests.cpp
        tests/optimize/loops/loop_unroller_tests.cpp
        tests/optimize/loops/round_joiner_tests.cpp
        tests/optimize/memory_places_tests.cpp
        tests/optimize/optimized_function.hpp
        tests/optimize/register_definitions_tests.cpp
        tests/optimize/register_replacements_tests.cpp
        tests/optimize/repeated/calculation_reuser_tests.cpp
        tests/optimize/repeated/compared_check_remover_tests.cpp
        tests/optimize/repeated/equal_instructions_tests.cpp
        tests/optimize/repeated/known_check_remover_tests.cpp
        tests/optimize/repeated/load_reuser_tests.cpp
        tests/optimize/repeated/repeated_check_remover_tests.cpp
        tests/optimize/repeated/repeated_code.hpp
        tests/optimize/texts/text_count_remover_tests.cpp
        tests/optimize/unused/exchanged_types_tests.cpp
        tests/optimize/unused/overwritten_store_remover_tests.cpp
        tests/optimize/unused/unused_code_remover_tests.cpp
        tests/optimize/unused/unused_data_remover_tests.cpp
        tests/optimize/unused/unused_function_remover_tests.cpp
        tests/optimize/unused/unused_slot_remover_tests.cpp
        tests/optimize/unused/unused_variable_remover_tests.cpp
        tests/optimize/values/address_simplifier_tests.cpp
        tests/optimize/values/constant_calculator_tests.cpp
        tests/optimize/values/known_call_simplifier_tests.cpp
        tests/optimize/values/neutral_operand_remover_tests.cpp
        tests/optimize/values/power_of_two_simplifier_tests.cpp
        tests/optimize/values/select_simplifier_tests.cpp
        tests/optimize/values/simd_simplifier_tests.cpp
        tests/optimize/values/simplified_value.hpp
        tests/optimize/variables/copied_parts_tests.cpp
        tests/optimize/variables/copy_divider_tests.cpp
        tests/optimize/variables/divided_slot_tests.cpp
        tests/optimize/variables/joined_parts_tests.cpp
        tests/optimize/variables/slot_places_tests.cpp
        tests/optimize/variables/slot_remover_tests.cpp
        tests/optimize/variables/slot_uses_tests.cpp
        tests/emit/alias_emitter_tests.cpp
        tests/emit/array_copy_emitter_tests.cpp
        tests/emit/array_reference_emitter_tests.cpp
        tests/emit/bytecode_limit_check_tests.cpp
        tests/emit/new_array_emitter_tests.cpp
        tests/runtime/error_texts_tests.cpp
        tests/runtime/host_data_tests.cpp
        tests/runtime/host_function_object_list_tests.cpp
        tests/runtime/host_functions_tests.cpp
        tests/runtime/host_value_calls_tests.cpp
        tests/runtime/host_type_combinations_tests.cpp
        tests/runtime/host_characters_tests.cpp
        tests/runtime/host_types_tests.cpp
        tests/runtime/library_finder_tests.cpp
        tests/runtime/load_file_tests.cpp
        tests/runtime/memory/memory_manager_tests.cpp
        tests/runtime/loaded_program.hpp
        tests/runtime/object_creator_tests.cpp
        tests/runtime/removed_functions_tests.cpp
        tests/runtime/counted_token.hpp
        tests/runtime/function_creator_tests.cpp
        tests/runtime/function_type_differences_tests.cpp
        tests/runtime/owned_function_tests.cpp
        tests/runtime/owned_types_tests.cpp
        tests/runtime/program_checker_tests.cpp
        tests/runtime/program_tests_tests.cpp
        tests/runtime/runtime_end_tests.cpp
        tests/runtime/runtime_error_tests.cpp
        tests/runtime/runtime_string_tests.cpp
        tests/runtime/runtime_tests.cpp
        tests/runtime/text/created_text.hpp
        tests/runtime/text/text_comparison_tests.cpp
        tests/runtime/text/text_creator_tests.cpp
        tests/runtime/text/text_functions_tests.cpp
        tests/runtime/text/text_program_tests.cpp
        tests/runtime/thread_stack_tests.cpp
        tests/command/argument_parser_tests.cpp
        tests/command/command_dump_tests.cpp
        tests/command/command_folder_tests.cpp
        tests/command/command_output_tests.cpp
        tests/command/executable_builder_tests.cpp
        tests/command/command_tests.cpp
        tests/command/test_command_tests.cpp
        tests/command/test_finder_tests.cpp
        tests/compiler/compiler_tests.cpp
        tests/programs/added_numbers.hpp
        tests/programs/algorithm_programs_tests.cpp
        tests/programs/alias_programs_tests.cpp
        tests/programs/array_programs_tests.cpp
        tests/programs/constructor_programs_tests.cpp
        tests/programs/destructor_programs_tests.cpp
        tests/programs/move_programs_tests.cpp
        tests/programs/character_programs_tests.cpp
        tests/programs/enum_programs_tests.cpp
        tests/programs/host_function_value_programs_tests.cpp
        tests/programs/host_made_function_programs_tests.cpp
        tests/programs/host_struct_programs_tests.cpp
        tests/programs/random_program.cpp
        tests/programs/random_program.hpp
        tests/programs/random_programs_tests.cpp
        tests/programs/reference_programs_tests.cpp
        tests/programs/simd_array_programs_tests.cpp
        tests/programs/simd_programs_tests.cpp
        tests/programs/string_container_programs_tests.cpp
        tests/programs/string_programs_tests.cpp
        tests/programs/string_c_programs_tests.cpp
        tests/programs/string_host_programs_tests.cpp
        tests/programs/struct_programs_tests.cpp
        tests/programs/dynamic_array_programs_tests.cpp
        tests/programs/temporary_programs_tests.cpp
        tests/programs/text_operation_programs_tests.cpp
        tests/programs/c_function_programs_tests.cpp
        tests/programs/compiled_source.hpp
        tests/programs/control_flow_programs_tests.cpp
        tests/programs/conversion_programs_tests.cpp
        tests/programs/copied_struct_programs_tests.cpp
        tests/programs/external_function_value_programs_tests.cpp
        tests/programs/float_programs_tests.cpp
        tests/programs/import_programs_tests.cpp
        tests/programs/function_programs_tests.cpp
        tests/programs/function_value_programs_tests.cpp
        tests/programs/integer_programs_tests.cpp
        tests/programs/lambda_checks.hpp
        tests/programs/lambda_programs_tests.cpp
        tests/programs/moved_capture_programs_tests.cpp
        tests/programs/large_program_tests.cpp
        tests/programs/large_value_programs_tests.cpp
        tests/programs/lifetime_programs_tests.cpp
        tests/programs/loop_programs_tests.cpp
        tests/programs/lost_target_programs_tests.cpp
        tests/programs/macro_programs_tests.cpp
        tests/programs/module_lifetime_programs_tests.cpp
        tests/programs/module_programs_tests.cpp
        tests/programs/object_programs_tests.cpp
        tests/programs/owned_host_programs_tests.cpp
        tests/programs/owned_lambda_programs_tests.cpp
        tests/programs/runtime_error_programs_tests.cpp
        tests/programs/select_programs_tests.cpp
        tests/programs/stored_program.hpp
        tests/ast/ast_node_tests.cpp
        tests/ast/ast_printer_tests.cpp
        tests/shared/circle_finder_tests.cpp
        tests/shared/cstring_tests.cpp
        tests/shared/grouped_values_tests.cpp
        tests/shared/number_text_tests.cpp
        tests/shared/quoted_text_tests.cpp
        tests/shared/text_header_tests.cpp
        tests/shared/runtime/embedded_program_tests.cpp
        tests/shared/runtime/executable_copy.hpp
        tests/shared/runtime/executable_path_tests.cpp
        tests/shared/runtime/program_runner_tests.cpp
        tests/shared/runtime/run_process.hpp
        tests/shared/runtime/runtime_command_tests.cpp
        tests/shared/runtime/standalone_program_tests.cpp
        tests/shared/toolset_version_tests.cpp
        tests/shared/unicode_tests.cpp
        tests/backend/executed_program.hpp
        tests/backend/machine_program_tests.cpp
        tests/backend/lowering/argument_copier_tests.cpp
        tests/backend/lowering/block_end_lowering_tests.cpp
        tests/backend/lowering/call_lowering_tests.cpp
        tests/backend/lowering/call_slot_sizes_tests.cpp
        tests/backend/lowering/check_lowering_tests.cpp
        tests/backend/lowering/comparison_lowering_tests.cpp
        tests/backend/lowering/conversion_lowering_tests.cpp
        tests/backend/lowering/external_call_lowering_tests.cpp
        tests/backend/lowering/failure_exits_tests.cpp
        tests/backend/lowering/float_lowering_tests.cpp
        tests/backend/lowering/function_lowering_tests.cpp
        tests/backend/lowering/integer_lowering_tests.cpp
        tests/backend/lowering/known_values_tests.cpp
        tests/backend/lowering/largest_function_tests.cpp
        tests/backend/lowering/memory_lowering_tests.cpp
        tests/backend/lowering/memory_parts_tests.cpp
        tests/backend/lowering/parameter_passing_tests.cpp
        tests/backend/lowering/register_uses_tests.cpp
        tests/backend/lowering/runtime_call_lowering_tests.cpp
        tests/backend/lowering/select_lowering_tests.cpp
        tests/backend/lowering/simd_lowering_tests.cpp
        tests/backend/machine/c_call_operations_tests.cpp
        tests/backend/machine/c_struct_call_tests.cpp
        tests/backend/machine/comparison_operations_tests.cpp
        tests/backend/machine/conversion_operations_tests.cpp
        tests/backend/machine/float_operations_tests.cpp
        tests/backend/machine/function_operations_tests.cpp
        tests/backend/machine/generated_code.hpp
        tests/backend/machine/integer_operations_tests.cpp
        tests/backend/machine/large_frame_operations_tests.cpp
        tests/backend/machine/program_entry_tests.cpp
        tests/backend/machine/shared_slots_tests.cpp
        tests/backend/machine/simd_calculations_tests.cpp
        tests/backend/machine/simd_elements_tests.cpp
        tests/backend/machine/simd_operations_tests.cpp
        tests/backend/machine/simd_values.hpp
        tests/backend/machine/stack_check_operations_tests.cpp
        tests/backend/machine/value_operations_tests.cpp
        tests/bytecode/built_function.hpp
        tests/bytecode/block_dominance_tests.cpp
        tests/bytecode/block_verifier_tests.cpp
        tests/bytecode/bytecode_printer_tests.cpp
        tests/bytecode/bytecode_verifier_tests.cpp
        tests/bytecode/external_function_verifier_tests.cpp
        tests/bytecode/function_builder_tests.cpp
        tests/bytecode/declared_type_tests.cpp
        tests/bytecode/host_function_verifier_tests.cpp
        tests/bytecode/instruction_verifier_tests.cpp
        tests/bytecode/reachable_blocks_tests.cpp
        tests/bytecode/register_verifier_tests.cpp
        tests/bytecode/simd_shape_tests.cpp
        tests/bytecode/simd_usage_tests.cpp
        tests/bytecode/struct_description_verifier_tests.cpp
        tests/bytecode/file/byte_reader_tests.cpp
        tests/bytecode/file/byte_writer_tests.cpp
        tests/bytecode/file/bytecode_file_tests.cpp
        tests/bytecode/file/checksum_tests.cpp
        tests/bytecode/file/file_bytes.hpp
        tests/bytecode/instructions/block_end_instructions_tests.cpp
        tests/bytecode/instructions/call_instructions_tests.cpp
        tests/bytecode/instructions/check_instructions_tests.cpp
        tests/bytecode/instructions/comparison_instructions_tests.cpp
        tests/bytecode/instructions/constant_instructions_tests.cpp
        tests/bytecode/instructions/conversion_instructions_tests.cpp
        tests/bytecode/instructions/float_instructions_tests.cpp
        tests/bytecode/instructions/integer_instructions_tests.cpp
        tests/bytecode/instructions/memory_instructions_tests.cpp
        tests/bytecode/instructions/simd_instructions_tests.cpp
        tests/emit/emitted_source.hpp
        tests/emit/external_functions_tests.cpp
        tests/emit/assignment_emitter_tests.cpp
        tests/emit/bytecode_emitter_tests.cpp
        tests/emit/character_conversion_emitter_tests.cpp
        tests/emit/character_value_tests.cpp
        tests/emit/conversion_emitter_tests.cpp
        tests/emit/expression_emitter_tests.cpp
        tests/emit/function_call_emitter_tests.cpp
        tests/emit/function_value_call_emitter_tests.cpp
        tests/emit/function_value_emitter_tests.cpp
        tests/emit/host_value_emitter_tests.cpp
        tests/emit/lambda_emitter_tests.cpp
        tests/emit/literal_emitter_tests.cpp
        tests/emit/loop_emitter_tests.cpp
        tests/emit/new_object_emitter_tests.cpp
        tests/emit/release_emitter_tests.cpp
        tests/emit/constructor_fields_tests.cpp
        tests/emit/move_assignment_emitter_tests.cpp
        tests/emit/moved_value_replacer_tests.cpp
        tests/emit/moved_value_emitter_tests.cpp
        tests/emit/value_replacer_tests.cpp
        tests/emit/zero_value_replacer_tests.cpp
        tests/emit/variable_flags_tests.cpp
        tests/emit/release_function_emitter_tests.cpp
        tests/emit/release_rules_tests.cpp
        tests/emit/declaration_emitter_tests.cpp
        tests/emit/end_function_emitter_tests.cpp
        tests/emit/scope_tracker_tests.cpp
        tests/emit/simd_emitter_tests.cpp
        tests/emit/step_function_emitter_tests.cpp
        tests/emit/struct_function_emitter_tests.cpp
        tests/emit/statement_emitter_tests.cpp
        tests/emit/structs_and_references_tests.cpp
        tests/emit/temporary_places_tests.cpp
        tests/emit/character_emitter_tests.cpp
        tests/emit/character_loop_emitter_tests.cpp
        tests/emit/constant_texts_tests.cpp
        tests/emit/loose_text_emitter_tests.cpp
        tests/emit/share_function_emitter_tests.cpp
        tests/emit/substring_emitter_tests.cpp
        tests/emit/text_comparison_emitter_tests.cpp
        tests/emit/text_count_emitter_tests.cpp
        tests/emit/text_emitter_tests.cpp
        tests/emit/text_join_emitter_tests.cpp
        tests/emit/preserved_definitions_tests.cpp
        tests/emit/tested_functions_tests.cpp
        tests/emit/type_list_emitter_tests.cpp
        tests/emit/variable_emitter_tests.cpp
        tests/lexer/lexer_tests.cpp
        tests/parser/parsed_source.hpp
        tests/parser/parser_tests.cpp
        tests/parser/code_map_tests.cpp
        tests/parser/range_capture_test.cpp
        tests/parser/parser_scan_tests.cpp
        tests/parser/several_files_tests.cpp
        tests/meta/module_definition_tests.cpp
        tests/meta/name_table_tests.cpp
        tests/meta/type_definition_tests.cpp
        tests/meta/simd_rules_tests.cpp
        tests/meta/struct_layout_tests.cpp
        tests/meta/function_definition_tests.cpp
        tests/meta/program_structure_tests.cpp
        tests/meta/constant_evaluator_tests.cpp
        tests/meta/definition_builder_tests.cpp
        tests/meta/type_checker_tests.cpp
        tests/parser/type_expression_parser_tests.cpp
        tests/parser/function_parser_tests.cpp
        tests/parser/function_value_builder_tests.cpp
        tests/parser/struct_parser_tests.cpp
        tests/parser/same_name_struct_tests.cpp
        tests/parser/constructor_tests.cpp
        tests/parser/generic_alias_tests.cpp
        tests/parser/initializer_list_tests.cpp
        tests/parser/allocation_tests.cpp
        tests/parser/new_array_tests.cpp
        tests/parser/length_tests.cpp
        tests/parser/character_tests.cpp
        tests/parser/text_function_tests.cpp
        tests/parser/conditional_expression_tests.cpp
        tests/parser/increment_tests.cpp
        tests/parser/simd_array_calculation_tests.cpp
        tests/parser/alias_array_tests.cpp
        tests/parser/alias_expression_tests.cpp
        tests/parser/simd_expression_tests.cpp
        tests/parser/simd_type_tests.cpp
        tests/parser/sizeof_tests.cpp
        tests/parser/enum_tests.cpp
        tests/parser/constant_tests.cpp
        tests/parser/member_access_tests.cpp
        tests/parser/instance_parser_tests.cpp
        tests/parser/expression_types_tests.cpp
        tests/parser/overload_tests.cpp
        tests/parser/generated_definition_tests.cpp
        tests/lsp/definition_finder_tests.cpp
        tests/lsp/document_uri_tests.cpp
        tests/lsp/editor_session.hpp
        tests/lsp/feature_tests.cpp
        tests/lsp/language_server_tests.cpp
        tests/lsp/half_typed_program_tests.cpp
        tests/lsp/language_server_process_tests.cpp
        tests/lsp/marked_program.hpp
        tests/lsp/message_connection_tests.cpp
        tests/lsp/message_queue_tests.cpp
        tests/lsp/name_reader_tests.cpp
        tests/lsp/program_list_tests.cpp
        tests/lsp/protocol_conversion_tests.cpp
        tests/lsp/source_text_tests.cpp
        tests/parser/definition_position_tests.cpp
        tests/vscode/extension_tests.cpp
        tests/parser/lambda_tests.cpp
        tests/parser/generic_arguments_tests.cpp
        tests/parser/function_instance_tests.cpp
        tests/parser/body_parser_tests.cpp
        tests/parser/foreach_tests.cpp
        tests/parser/module_statement_tests.cpp
        tests/parser/private_declaration_tests.cpp
        tests/parser/assignment_tests.cpp
        tests/parser/attribute_tests.cpp
        tests/parser/attributes/alias_attribute_tests.cpp
        tests/parser/attributes/attribute_parser_tests.cpp
        tests/parser/attributes/attribute_target_tests.cpp
        tests/parser/attributes/macro_attribute_tests.cpp
        tests/parser/attributes/preserve_attribute_tests.cpp
        tests/parser/attributes/test_attribute_tests.cpp
        tests/parser/inferred_type_tests.cpp
        tests/parser/definition_error_tests.cpp
        tests/analysis/analyzed_source.hpp
        tests/analysis/analysis_context_tests.cpp
        tests/analysis/array_calculation_check_tests.cpp
        tests/analysis/call_argument_check_tests.cpp
        tests/analysis/code_analyzer_tests.cpp
        tests/analysis/code_walker_tests.cpp
        tests/analysis/constant_field_check_tests.cpp
        tests/analysis/constant_method_check_tests.cpp
        tests/analysis/constructor_field_check_tests.cpp
        tests/analysis/conversion_tests.cpp
        tests/analysis/flow_tracker_tests.cpp
        tests/analysis/macro_circle_check_tests.cpp
        tests/analysis/module_variable_check_tests.cpp
        tests/analysis/move_source_check_tests.cpp
        tests/analysis/moved_variable_check_tests.cpp
        tests/analysis/null_value_check_tests.cpp
        tests/analysis/ownership_check_tests.cpp
        tests/analysis/reference_target_check_tests.cpp
        tests/analysis/released_object_check_tests.cpp
        tests/analysis/return_path_check_tests.cpp
        tests/analysis/test_use_check_tests.cpp
        tests/analysis/specification_example_tests.cpp
        tests/analysis/value_copy_check_tests.cpp
        tests/analysis/value_type_check_tests.cpp
        tests/benchmark/repeated_programs_tests.cpp
        tests/benchmark/source_generator_tests.cpp
        tests/parser/variable_identity_tests.cpp
        tests/parser/expression_parser_tests.cpp
        benchmark/large_definitions.cpp
        benchmark/large_definitions.hpp
        benchmark/program_kinds.cpp
        benchmark/program_kinds.hpp
        benchmark/repeated_programs.cpp
        benchmark/repeated_programs.hpp
        benchmark/source_generator.cpp
        benchmark/source_generator.hpp)

if (APPLE)
    target_sources(tests PRIVATE tests/shared/runtime/platform/macos/embedded_program_tests.cpp tests/shared/runtime/platform/macos/run_process.cpp tests/shared/runtime/platform/macos/standalone_program_tests.cpp tests/shared/runtime/platform/macos/universal_file.hpp)
elseif (WIN32)
    target_sources(tests PRIVATE tests/shared/runtime/platform/windows/embedded_program_tests.cpp tests/shared/runtime/platform/windows/run_process.cpp)
endif ()

target_include_directories(tests PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(tests PRIVATE lib_shade_command lib_shade_compiler lib_shade_lsp lib_shade_shared_runtime shade_runtime)
target_link_libraries(tests PRIVATE shade_test_library GTest::gtest_main )
target_compile_definitions(tests PRIVATE SHADE_TEST_LIBRARY_FOLDER="$<TARGET_FILE_DIR:shade_test_library>")
target_compile_definitions(tests PRIVATE SHADE_TEST_COMMAND_FOLDER="$<TARGET_FILE_DIR:tests>")
target_compile_definitions(tests PRIVATE SHADE_TEST_EXTENSION_FOLDER="${PROJECT_SOURCE_DIR}/integrations/vscode")
target_compile_definitions(tests PRIVATE SHADE_TEST_PROGRAMS_FOLDER="${PROJECT_SOURCE_DIR}/tests/programs")
target_compile_definitions(tests PRIVATE SHADE_TEST_STANDARD_LIBRARY_FOLDER="${PROJECT_SOURCE_DIR}/lib/std/shade")
target_compile_definitions(tests PRIVATE SHADE_TEST_SHADE_RUN="$<TARGET_FILE:shade-run>" SHADE_TEST_HOST_PROGRAM="$<TARGET_FILE:shade_test_host>" SHADE_TEST_LANGUAGE_SERVER="$<TARGET_FILE:shade-lsp>")
#the tests start these programs
add_dependencies(tests shade shade-lsp shade-run shade_test_host)

include(GoogleTest)
gtest_discover_tests(tests)

add_executable(benchmark benchmark/main.cpp
        benchmark/nanobench.cpp
        benchmark/analysis_benchmarks.cpp
        benchmark/analysis_benchmarks.hpp
        benchmark/ast_benchmarks.cpp
        benchmark/ast_benchmarks.hpp
        benchmark/backend_benchmarks.cpp
        benchmark/backend_benchmarks.hpp
        benchmark/bytecode_benchmarks.cpp
        benchmark/bytecode_benchmarks.hpp
        benchmark/compiler_benchmarks.cpp
        benchmark/compiler_benchmarks.hpp
        benchmark/emit_benchmarks.cpp
        benchmark/emit_benchmarks.hpp
        benchmark/emitted_program.cpp
        benchmark/emitted_program.hpp
        benchmark/large_definitions.cpp
        benchmark/large_definitions.hpp
        benchmark/lexer_benchmarks.cpp
        benchmark/lexer_benchmarks.hpp
        benchmark/meta_benchmarks.cpp
        benchmark/meta_benchmarks.hpp
        benchmark/optimize_benchmarks.cpp
        benchmark/optimize_benchmarks.hpp
        benchmark/parser_benchmarks.cpp
        benchmark/parser_benchmarks.hpp
        benchmark/parsed_program.cpp
        benchmark/parsed_program.hpp
        benchmark/program_kinds.cpp
        benchmark/program_kinds.hpp
        benchmark/repeated_programs.cpp
        benchmark/repeated_programs.hpp
        benchmark/runtime_benchmarks.cpp
        benchmark/runtime_benchmarks.hpp
        benchmark/source_generator.cpp
        benchmark/source_generator.hpp)
target_include_directories(benchmark PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(benchmark PRIVATE lib_shade_compiler shade_runtime)
target_compile_definitions(benchmark PRIVATE SHADE_TEST_PROGRAMS_FOLDER="${PROJECT_SOURCE_DIR}/tests/programs")
