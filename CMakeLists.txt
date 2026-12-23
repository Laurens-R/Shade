cmake_minimum_required(VERSION 4.3)
project(shade)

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
        shared/utils/cstring.hpp
        shared/utils/cstring.cpp
        shared/utils/dense_enum_map.hpp
        shared/utils/flagutils.hpp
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
        shared/bytecode/bytecode_type.hpp
        shared/bytecode/bytecode_verifier.cpp
        shared/bytecode/bytecode_verifier.hpp
        shared/bytecode/function_builder.cpp
        shared/bytecode/function_builder.hpp
        shared/bytecode/function_signature.hpp
        shared/bytecode/instruction.hpp
        shared/bytecode/instruction_verifier.cpp
        shared/bytecode/instruction_verifier.hpp
        shared/bytecode/instruction_writer.cpp
        shared/bytecode/instruction_writer.hpp
        shared/bytecode/opcode.hpp
        shared/bytecode/opcode_properties.hpp
        shared/bytecode/opcode_table.hpp
        shared/bytecode/register_verifier.cpp
        shared/bytecode/register_verifier.hpp
        shared/bytecode/runtime_error_kind.hpp
        shared/bytecode/typed_instruction.hpp
        shared/bytecode/verification_error.hpp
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
        shared/bytecode/instructions/memory_instructions.hpp)

SET( LIB_SHADE_COMPILER

       compiler/lang/spelling.hpp
       compiler/parser/parser.cpp
       compiler/parser/parser.hpp
       compiler/parser/scanning/range_parser.cpp
       compiler/parser/scanning/range_parser.hpp
       compiler/lexer/lexer.hpp
       compiler/lexer/lexer.cpp
       compiler/compile_context.cpp
       compiler/compile_context.hpp
       compiler/compiler.cpp
       compiler/compiler.hpp
       compiler/meta/type_definition.cpp
       compiler/meta/type_definition.hpp
       compiler/meta/layout_state.hpp
       compiler/meta/array_part.cpp
       compiler/meta/array_part.hpp
       compiler/meta/function_type.hpp
       compiler/meta/definition_builder.cpp
       compiler/meta/definition_builder.hpp
       compiler/meta/generated_origin.hpp
       compiler/meta/generic_scope.cpp
       compiler/meta/generic_scope.hpp
       compiler/meta/program_structure.cpp
       compiler/meta/program_structure.hpp
       compiler/compiler_exception.hpp
       compiler/meta/function_definition.cpp
       compiler/meta/function_definition.hpp
       compiler/meta/attribute_instance.hpp
       compiler/ast/ast_node.cpp
       compiler/ast/ast_node.hpp
       compiler/ast/variable_identity.hpp
        compiler/lang/ops_and_actions.hpp
       compiler/meta/module_definition.cpp
       compiler/meta/module_definition.hpp
       compiler/lang/path_utils.hpp
        compiler/parser/scanning/range_keys.hpp
        compiler/lang/path_utils.cpp
        compiler/parser/parsing/attribute_parser.cpp
        compiler/parser/parsing/attribute_parser.hpp
        compiler/parser/parsing/struct_parser.cpp
        compiler/parser/parsing/struct_parser.hpp
        compiler/parser/parsing/typed_declaration_parser.cpp
        compiler/parser/parsing/typed_declaration_parser.hpp
        compiler/parser/parsing/type_expression_parser.cpp
        compiler/parser/parsing/type_expression_parser.hpp
        compiler/parser/parsing/generic_parameter_parser.cpp
        compiler/parser/parsing/generic_parameter_parser.hpp
        compiler/generic_use_scope.hpp
        compiler/analysis/all_checks.hpp
        compiler/analysis/analysis_context.cpp
        compiler/analysis/analysis_context.hpp
        compiler/analysis/code_analyzer.cpp
        compiler/analysis/code_analyzer.hpp
        compiler/analysis/code_walker.hpp
        compiler/analysis/flow_tracker.cpp
        compiler/analysis/flow_tracker.hpp
        compiler/analysis/value_use.hpp
        compiler/analysis/variable_use.hpp
        compiler/analysis/checks/call_argument_check.cpp
        compiler/analysis/checks/call_argument_check.hpp
        compiler/analysis/checks/constant_field_check.cpp
        compiler/analysis/checks/constant_field_check.hpp
        compiler/analysis/checks/constructor_field_check.cpp
        compiler/analysis/checks/constructor_field_check.hpp
        compiler/analysis/checks/module_variable_check.cpp
        compiler/analysis/checks/module_variable_check.hpp
        compiler/analysis/checks/move_source_check.cpp
        compiler/analysis/checks/move_source_check.hpp
        compiler/analysis/checks/moved_variable_check.cpp
        compiler/analysis/checks/moved_variable_check.hpp
        compiler/analysis/checks/null_value_check.cpp
        compiler/analysis/checks/null_value_check.hpp
        compiler/analysis/checks/ownership_check.cpp
        compiler/analysis/checks/ownership_check.hpp
        compiler/analysis/checks/reference_target_check.cpp
        compiler/analysis/checks/reference_target_check.hpp
        compiler/analysis/checks/released_object_check.cpp
        compiler/analysis/checks/released_object_check.hpp
        compiler/analysis/checks/return_path_check.cpp
        compiler/analysis/checks/return_path_check.hpp
        compiler/analysis/checks/value_copy_check.cpp
        compiler/analysis/checks/value_copy_check.hpp
        compiler/analysis/checks/value_type_check.cpp
        compiler/analysis/checks/value_type_check.hpp
        compiler/compile_options.hpp
        compiler/emit/bytecode_emitter.cpp
        compiler/emit/bytecode_emitter.hpp
        compiler/emit/definition_numbers.cpp
        compiler/emit/definition_numbers.hpp
        compiler/emit/emitted_place.hpp
        compiler/emit/emitted_value.hpp
        compiler/emit/expression_emitter.cpp
        compiler/emit/expression_emitter.hpp
        compiler/emit/function_context.cpp
        compiler/emit/function_context.hpp
        compiler/emit/loop_blocks.hpp
        compiler/emit/place_emitter.cpp
        compiler/emit/place_emitter.hpp
        compiler/emit/statement_emitter.cpp
        compiler/emit/statement_emitter.hpp
        compiler/emit/type_translator.cpp
        compiler/emit/type_translator.hpp
        compiler/emit/assignments/assignment_emitter.cpp
        compiler/emit/assignments/assignment_emitter.hpp
        compiler/emit/assignments/compound_assignment_emitter.cpp
        compiler/emit/assignments/compound_assignment_emitter.hpp
        compiler/emit/assignments/declaration_emitter.cpp
        compiler/emit/assignments/declaration_emitter.hpp
        compiler/emit/assignments/value_assignment_emitter.cpp
        compiler/emit/assignments/value_assignment_emitter.hpp
        compiler/emit/calls/argument_emitter.cpp
        compiler/emit/calls/argument_emitter.hpp
        compiler/emit/calls/function_call_emitter.cpp
        compiler/emit/calls/function_call_emitter.hpp
        compiler/emit/conversions/boolean_conversion_emitter.cpp
        compiler/emit/conversions/boolean_conversion_emitter.hpp
        compiler/emit/conversions/conversion_emitter.cpp
        compiler/emit/conversions/conversion_emitter.hpp
        compiler/emit/conversions/number_conversion_emitter.cpp
        compiler/emit/conversions/number_conversion_emitter.hpp
        compiler/emit/creation/zero_value_emitter.cpp
        compiler/emit/creation/zero_value_emitter.hpp
        compiler/emit/expressions/arithmetic_emitter.cpp
        compiler/emit/expressions/arithmetic_emitter.hpp
        compiler/emit/expressions/bitwise_emitter.cpp
        compiler/emit/expressions/bitwise_emitter.hpp
        compiler/emit/expressions/comparison_emitter.cpp
        compiler/emit/expressions/comparison_emitter.hpp
        compiler/emit/expressions/conditional_expression_emitter.cpp
        compiler/emit/expressions/conditional_expression_emitter.hpp
        compiler/emit/expressions/increment_emitter.cpp
        compiler/emit/expressions/increment_emitter.hpp
        compiler/emit/expressions/literal_emitter.cpp
        compiler/emit/expressions/literal_emitter.hpp
        compiler/emit/expressions/logical_emitter.cpp
        compiler/emit/expressions/logical_emitter.hpp
        compiler/emit/expressions/variable_value_emitter.cpp
        compiler/emit/expressions/variable_value_emitter.hpp
        compiler/emit/places/variable_emitter.cpp
        compiler/emit/places/variable_emitter.hpp
        compiler/emit/statements/exit_emitter.cpp
        compiler/emit/statements/exit_emitter.hpp
        compiler/emit/statements/for_emitter.cpp
        compiler/emit/statements/for_emitter.hpp
        compiler/emit/statements/if_emitter.cpp
        compiler/emit/statements/if_emitter.hpp
        compiler/emit/statements/loop_exit_emitter.cpp
        compiler/emit/statements/loop_exit_emitter.hpp
        compiler/emit/statements/return_emitter.cpp
        compiler/emit/statements/return_emitter.hpp
        compiler/emit/statements/while_emitter.cpp
        compiler/emit/statements/while_emitter.hpp
        compiler/parser/parsing/instance_parser.cpp
        compiler/parser/parsing/instance_parser.hpp
        compiler/parser/parsing/constant_expression_parser.cpp
        compiler/parser/parsing/constant_expression_parser.hpp
        compiler/parser/parsing/enum_parser.cpp
        compiler/parser/parsing/enum_parser.hpp
        compiler/parser/scanning/parse_methods.cpp
        compiler/parser/scanning/parse_methods.hpp
        compiler/parser/parsing/function_parser.cpp
        compiler/parser/parsing/function_parser.hpp
        compiler/meta/definition_pointer.hpp
        compiler/ast/loop_condition.cpp
        compiler/ast/loop_condition.hpp
        compiler/meta/module_statement.cpp
        compiler/meta/module_statement.hpp
        compiler/meta/type_expression.cpp
        compiler/meta/type_expression.hpp
        compiler/parser/parsing/expression_parser.cpp
        compiler/parser/parsing/expression_parser.hpp
        compiler/lang/symbol_utils.cpp
        compiler/lang/symbol_utils.hpp
        compiler/meta/chosen_function.hpp
        compiler/meta/function_kind.hpp
        compiler/meta/constant_evaluator.cpp
        compiler/meta/constant_evaluator.hpp
        compiler/meta/instance_origin.hpp
        compiler/meta/instance_queue.hpp
        compiler/meta/source_position.hpp
        compiler/meta/operation_types.hpp
        compiler/meta/type_checker.cpp
        compiler/meta/type_checker.hpp
        compiler/meta/type_error.cpp
        compiler/meta/type_error.hpp
        compiler/parser/parsing/token_utils.cpp
        compiler/parser/parsing/token_utils.hpp
        compiler/meta/value_converter.cpp
        compiler/meta/value_converter.hpp
        compiler/meta/variable_definition.cpp
        compiler/meta/variable_definition.hpp
        compiler/parser/parsing/conditional_parser.cpp
        compiler/parser/parsing/conditional_parser.hpp
        compiler/parser/parsing/body_parser.cpp
        compiler/parser/parsing/body_parser.hpp
        compiler/parser/parsing/block_scope.cpp
        compiler/parser/parsing/block_scope.hpp
        compiler/parser/parsing/host_type.hpp
        compiler/parser/parsing/found_variable.cpp
        compiler/parser/parsing/found_variable.hpp
        compiler/parser/parsing/lambda_parser.cpp
        compiler/parser/parsing/lambda_parser.hpp
        compiler/parser/parsing/loop_parser.cpp
        compiler/parser/parsing/loop_parser.hpp
        compiler/parser/scanning/parsed_ranges.cpp
        compiler/parser/scanning/parsed_ranges.hpp
        compiler/parser/scanning/range_scanner.cpp
        compiler/parser/scanning/range_scanner.hpp
        compiler/parser/parsing/definition_parser.cpp
        compiler/parser/parsing/definition_parser.hpp
        compiler/parser/parsing/error_marker.cpp
        compiler/parser/parsing/error_marker.hpp
        compiler/lexer/language_token.hpp
        compiler/lexer/token_kind.hpp
)

SET( LIB_SHADE_RUNTIME
        runtime/runtime.cpp)

#the machine layer has a folder for each processor, and only the one of this build is used
if (CMAKE_OSX_ARCHITECTURES)
    set(SHADE_PROCESSOR ${CMAKE_OSX_ARCHITECTURES})
else ()
    set(SHADE_PROCESSOR ${CMAKE_SYSTEM_PROCESSOR})
endif ()

if (SHADE_PROCESSOR MATCHES "^(arm64|ARM64|aarch64)$")
    set(MACHINE_FOLDER backend/machine/arm64)
elseif (SHADE_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(MACHINE_FOLDER backend/machine/x64)
else ()
    message(FATAL_ERROR "There is no machine layer for the processor ${SHADE_PROCESSOR}.")
endif ()

SET( LIB_SHADE_BACKEND
        backend/backend_exception.hpp
        backend/call_positions.cpp
        backend/call_positions.hpp
        backend/execution_error.hpp
        backend/execution_result.hpp
        backend/leave_reason.hpp
        backend/lowering/argument_copier.cpp
        backend/lowering/argument_copier.hpp
        backend/lowering/block_end_lowering.cpp
        backend/lowering/block_end_lowering.hpp
        backend/lowering/call_lowering.cpp
        backend/lowering/call_lowering.hpp
        backend/lowering/check_lowering.cpp
        backend/lowering/check_lowering.hpp
        backend/lowering/comparison_lowering.cpp
        backend/lowering/comparison_lowering.hpp
        backend/lowering/constant_lowering.cpp
        backend/lowering/constant_lowering.hpp
        backend/lowering/conversion_lowering.cpp
        backend/lowering/conversion_lowering.hpp
        backend/lowering/entry_lowering.cpp
        backend/lowering/entry_lowering.hpp
        backend/lowering/failure_exits.cpp
        backend/lowering/failure_exits.hpp
        backend/lowering/float_lowering.cpp
        backend/lowering/float_lowering.hpp
        backend/lowering/function_lowering.cpp
        backend/lowering/function_lowering.hpp
        backend/lowering/instruction_lowering.cpp
        backend/lowering/instruction_lowering.hpp
        backend/lowering/integer_lowering.cpp
        backend/lowering/integer_lowering.hpp
        backend/lowering/lowering_context.cpp
        backend/lowering/lowering_context.hpp
        backend/lowering/memory_lowering.cpp
        backend/lowering/memory_lowering.hpp
        backend/lowering/parameter_passing.cpp
        backend/lowering/parameter_passing.hpp
        backend/lowering/program_lowering_context.hpp
        backend/lowering/register_types.hpp
        backend/machine/code_memory.hpp
        backend/machine/comparison_kind.hpp
        backend/machine/comparison_operations.hpp
        backend/machine/control_operations.hpp
        backend/machine/conversion_operations.hpp
        backend/machine/executable_code.cpp
        backend/machine/executable_code.hpp
        backend/machine/execution_state.hpp
        backend/machine/float_operations.cpp
        backend/machine/float_operations.hpp
        backend/machine/function_operations.cpp
        backend/machine/function_operations.hpp
        backend/machine/integer_operations.hpp
        backend/machine/machine_code.cpp
        backend/machine/machine_code.hpp
        backend/machine/machine_function.hpp
        backend/machine/machine_label.hpp
        backend/machine/machine_register.hpp
        backend/machine/machine_signature.hpp
        backend/machine/machine_slot.hpp
        backend/machine/machine_state.cpp
        backend/machine/machine_state.hpp
        backend/machine/machine_type.hpp
        backend/machine/processor_registers.hpp
        backend/machine/program_entry.hpp
        backend/machine/stack_check.hpp
        backend/machine/stack_check_operations.hpp
        backend/machine/value_operations.cpp
        backend/machine/value_operations.hpp
        backend/machine_code_generator.cpp
        backend/machine_code_generator.hpp
        backend/machine_program.cpp
        backend/machine_program.hpp
        backend/program_memory.cpp
        backend/program_memory.hpp
        ${MACHINE_FOLDER}/comparison_operations.cpp
        ${MACHINE_FOLDER}/control_operations.cpp
        ${MACHINE_FOLDER}/conversion_operations.cpp
        ${MACHINE_FOLDER}/float_operations.cpp
        ${MACHINE_FOLDER}/integer_operations.cpp
        ${MACHINE_FOLDER}/processor_registers.cpp
        ${MACHINE_FOLDER}/program_entry.cpp
        ${MACHINE_FOLDER}/stack_check_operations.cpp
        ${MACHINE_FOLDER}/value_operations.cpp
)

#operations that take several steps on x64
if (MACHINE_FOLDER STREQUAL backend/machine/x64)
    list(APPEND LIB_SHADE_BACKEND
            backend/machine/x64/float_to_integer.cpp
            backend/machine/x64/float_to_integer.hpp
            backend/machine/x64/signed_division.cpp
            backend/machine/x64/signed_division.hpp
            backend/machine/x64/unsigned_to_float.cpp
            backend/machine/x64/unsigned_to_float.hpp)
endif ()

set(ASMJIT_STATIC ON)
set(ASMJIT_NO_FOREIGN ON)
set(ASMJIT_NO_UJIT ON)
add_subdirectory(vendor/asmjit EXCLUDE_FROM_ALL SYSTEM)

add_library(lib_shade_shared OBJECT ${LIB_SHADE_SHARED})
target_include_directories(lib_shade_shared PUBLIC ${CMAKE_SOURCE_DIR})

add_library(lib_shade_compiler OBJECT ${LIB_SHADE_COMPILER})
target_include_directories(lib_shade_compiler PUBLIC ${CMAKE_SOURCE_DIR})

add_library(lib_shade_backend OBJECT ${LIB_SHADE_BACKEND})
target_include_directories(lib_shade_backend PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(lib_shade_backend PRIVATE asmjit::asmjit)

add_library(lib_shade_runtime OBJECT ${LIB_SHADE_RUNTIME})
target_include_directories(lib_shade_runtime PUBLIC ${CMAKE_SOURCE_DIR})

add_executable (shade main.cpp)
target_include_directories(shade PUBLIC {CMAKE_SOURCE_DIR})
target_link_libraries(shade PRIVATE lib_shade_compiler lib_shade_runtime lib_shade_backend lib_shade_shared asmjit::asmjit)

add_subdirectory(vendor/googletest)
enable_testing()
add_executable(tests tests/lang/namespace_tests.cpp
        tests/ast/ast_node_tests.cpp
        tests/shared/cstring_tests.cpp
        tests/backend/executed_program.hpp
        tests/backend/machine_program_tests.cpp
        tests/backend/lowering/argument_copier_tests.cpp
        tests/backend/lowering/block_end_lowering_tests.cpp
        tests/backend/lowering/call_lowering_tests.cpp
        tests/backend/lowering/check_lowering_tests.cpp
        tests/backend/lowering/comparison_lowering_tests.cpp
        tests/backend/lowering/conversion_lowering_tests.cpp
        tests/backend/lowering/float_lowering_tests.cpp
        tests/backend/lowering/function_lowering_tests.cpp
        tests/backend/lowering/integer_lowering_tests.cpp
        tests/backend/lowering/memory_lowering_tests.cpp
        tests/backend/machine/comparison_operations_tests.cpp
        tests/backend/machine/conversion_operations_tests.cpp
        tests/backend/machine/float_operations_tests.cpp
        tests/backend/machine/function_operations_tests.cpp
        tests/backend/machine/generated_code.hpp
        tests/backend/machine/integer_operations_tests.cpp
        tests/backend/machine/program_entry_tests.cpp
        tests/backend/machine/stack_check_operations_tests.cpp
        tests/backend/machine/value_operations_tests.cpp
        tests/bytecode/built_function.hpp
        tests/bytecode/block_dominance_tests.cpp
        tests/bytecode/block_verifier_tests.cpp
        tests/bytecode/bytecode_printer_tests.cpp
        tests/bytecode/bytecode_verifier_tests.cpp
        tests/bytecode/function_builder_tests.cpp
        tests/bytecode/instruction_verifier_tests.cpp
        tests/bytecode/register_verifier_tests.cpp
        tests/bytecode/instructions/block_end_instructions_tests.cpp
        tests/bytecode/instructions/call_instructions_tests.cpp
        tests/bytecode/instructions/check_instructions_tests.cpp
        tests/bytecode/instructions/comparison_instructions_tests.cpp
        tests/bytecode/instructions/constant_instructions_tests.cpp
        tests/bytecode/instructions/conversion_instructions_tests.cpp
        tests/bytecode/instructions/float_instructions_tests.cpp
        tests/bytecode/instructions/integer_instructions_tests.cpp
        tests/bytecode/instructions/memory_instructions_tests.cpp
        tests/emit/emitted_source.hpp
        tests/emit/assignment_emitter_tests.cpp
        tests/emit/bytecode_emitter_tests.cpp
        tests/emit/conversion_emitter_tests.cpp
        tests/emit/expression_emitter_tests.cpp
        tests/emit/function_call_emitter_tests.cpp
        tests/emit/literal_emitter_tests.cpp
        tests/emit/loop_emitter_tests.cpp
        tests/emit/statement_emitter_tests.cpp
        tests/emit/variable_emitter_tests.cpp
        tests/lexer/lexer_tests.cpp
        tests/parser/parsed_source.hpp
        tests/parser/parser_tests.cpp
        tests/parser/code_map_tests.cpp
        tests/parser/range_capture_test.cpp
        tests/parser/parser_scan_tests.cpp
        tests/meta/module_definition_tests.cpp
        tests/meta/type_definition_tests.cpp
        tests/meta/struct_layout_tests.cpp
        tests/meta/function_definition_tests.cpp
        tests/meta/program_structure_tests.cpp
        tests/meta/constant_evaluator_tests.cpp
        tests/meta/definition_builder_tests.cpp
        tests/meta/type_checker_tests.cpp
        tests/parser/type_expression_parser_tests.cpp
        tests/parser/function_parser_tests.cpp
        tests/parser/struct_parser_tests.cpp
        tests/parser/same_name_struct_tests.cpp
        tests/parser/constructor_tests.cpp
        tests/parser/initializer_list_tests.cpp
        tests/parser/allocation_tests.cpp
        tests/parser/new_array_tests.cpp
        tests/parser/length_tests.cpp
        tests/parser/conditional_expression_tests.cpp
        tests/parser/increment_tests.cpp
        tests/parser/sizeof_tests.cpp
        tests/parser/enum_tests.cpp
        tests/parser/constant_tests.cpp
        tests/parser/member_access_tests.cpp
        tests/parser/instance_parser_tests.cpp
        tests/parser/expression_types_tests.cpp
        tests/parser/overload_tests.cpp
        tests/parser/generated_definition_tests.cpp
        tests/parser/lambda_tests.cpp
        tests/parser/generic_arguments_tests.cpp
        tests/parser/function_instance_tests.cpp
        tests/parser/body_parser_tests.cpp
        tests/parser/foreach_tests.cpp
        tests/parser/module_statement_tests.cpp
        tests/parser/private_declaration_tests.cpp
        tests/parser/assignment_tests.cpp
        tests/parser/attribute_tests.cpp
        tests/parser/inferred_type_tests.cpp
        tests/parser/definition_error_tests.cpp
        tests/analysis/analyzed_source.hpp
        tests/analysis/analysis_context_tests.cpp
        tests/analysis/call_argument_check_tests.cpp
        tests/analysis/code_analyzer_tests.cpp
        tests/analysis/code_walker_tests.cpp
        tests/analysis/constant_field_check_tests.cpp
        tests/analysis/constructor_field_check_tests.cpp
        tests/analysis/conversion_tests.cpp
        tests/analysis/flow_tracker_tests.cpp
        tests/analysis/module_variable_check_tests.cpp
        tests/analysis/move_source_check_tests.cpp
        tests/analysis/moved_variable_check_tests.cpp
        tests/analysis/null_value_check_tests.cpp
        tests/analysis/ownership_check_tests.cpp
        tests/analysis/reference_target_check_tests.cpp
        tests/analysis/released_object_check_tests.cpp
        tests/analysis/return_path_check_tests.cpp
        tests/analysis/specification_example_tests.cpp
        tests/analysis/value_copy_check_tests.cpp
        tests/analysis/value_type_check_tests.cpp
        tests/benchmark/source_generator_tests.cpp
        tests/parser/variable_identity_tests.cpp
        tests/parser/expression_parser_tests.cpp
        benchmark/source_generator.cpp
        benchmark/source_generator.hpp)
target_include_directories(tests PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(tests PRIVATE lib_shade_compiler lib_shade_runtime lib_shade_backend lib_shade_shared asmjit::asmjit)
target_link_libraries(tests PRIVATE GTest::gtest_main )

include(GoogleTest)
gtest_discover_tests(tests)

add_executable(benchmark benchmark/main.cpp
        benchmark/nanobench.cpp
        benchmark/analysis_benchmarks.cpp
        benchmark/analysis_benchmarks.hpp
        benchmark/ast_benchmarks.cpp
        benchmark/ast_benchmarks.hpp
        benchmark/compiler_benchmarks.cpp
        benchmark/compiler_benchmarks.hpp
        benchmark/lexer_benchmarks.cpp
        benchmark/lexer_benchmarks.hpp
        benchmark/meta_benchmarks.cpp
        benchmark/meta_benchmarks.hpp
        benchmark/parser_benchmarks.cpp
        benchmark/parser_benchmarks.hpp
        benchmark/parsed_program.cpp
        benchmark/parsed_program.hpp
        benchmark/source_generator.cpp
        benchmark/source_generator.hpp)
target_include_directories(benchmark PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(benchmark PRIVATE lib_shade_compiler lib_shade_runtime lib_shade_backend lib_shade_shared asmjit::asmjit)
