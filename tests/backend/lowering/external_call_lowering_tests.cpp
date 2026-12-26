//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/external_target.hpp>
#include <compiler/backend/targets/native/function_origin.hpp>
#include <compiler/backend/targets/native/lowering/c_call_lowering.hpp>
#include <compiler/backend/targets/native/machine/c_call_operations.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>

#include "../../c_library/test_library.h"
#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::c_type;
using shade::external_function_kind;
using shade::external_function_number;
using shade::function_builder;
using shade::function_number;

namespace {
    /// What a call of the host received, and what it has to do.
    struct host_calls {
        std::vector<uint64_t> arguments;
        size_t argument_count = 0;
        uint64_t result = 0;
        bool must_end = false;
        const executed_program *inner_program = nullptr;
    };

    bool store_call(void *context, const uint64_t *arguments, uint64_t *result) {
        auto &calls = *static_cast<host_calls *>(context);
        calls.arguments.assign(arguments, arguments + calls.argument_count);

        if (calls.inner_program != nullptr) {
            std::vector<uint64_t> results(1);
            (void) calls.inner_program->machine->call(function_number{1}, std::vector<uint64_t>{20}, results);
            *result = results[0];
        } else if (calls.argument_count > 0) {
            *result = calls.result;
        }

        return calls.must_end;
    }

    /// A program of which function 0 passes its parameters to external function 0, and returns the result.
    void create_forwarding_program(executed_program &program, const shade::external_function &external) {
        program.program.external_functions = {external};
        const auto function = program.add_function(external.signature);
        function_builder builder(program.program, function);
        std::vector<shade::register_number> arguments;

        for (size_t index = 0; index < external.signature.parameters.size(); index++) {
            arguments.push_back(builder.get_parameter(block_number{0}, index));
        }

        builder.set_position({.file = shade::file_number{0}, .line = 12});
        builder.block_ends.return_values(builder.calls.call_external(external_function_number{0}, arguments));
    }

    /// Structs that look very small if only the lowest 32 bits of their size count: 0, 8 and 16 bytes.
    constexpr uint64_t very_large_sizes[] = {0x1'0000'0000, 0x1'0000'0008, 0x1'0000'0010};

    bytes_24 create_bytes_24() {
        return {{11, 22, 33}};
    }
}

TEST(external_call_lowering, host_function_receives_each_type) {
    host_calls calls{.argument_count = 7, .result = 0xFFFF'FFFF'FFFF'FFFE};
    executed_program program;
    create_forwarding_program(program, {.signature = {.parameters = {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64, bytecode_type::f32, bytecode_type::f64, bytecode_type::boolean}, .results = {bytecode_type::i64}}});
    program.generate({shade::host_target{.call = &store_call, .context = &calls}});

    EXPECT_EQ(program.run({0xFE, 0xFFFD, 0xFFFF'FFFC, 5, std::bit_cast<uint32_t>(1.5F), std::bit_cast<uint64_t>(-2.5), 1}), std::vector<uint64_t>{0xFFFF'FFFF'FFFF'FFFE});
    ASSERT_EQ(calls.arguments.size(), 7);
    EXPECT_EQ(calls.arguments[0] & 0xFF, 0xFE);
    EXPECT_EQ(calls.arguments[1] & 0xFFFF, 0xFFFD);
    EXPECT_EQ(calls.arguments[2] & 0xFFFF'FFFF, 0xFFFF'FFFC);
    EXPECT_EQ(calls.arguments[3], 5);
    EXPECT_EQ(calls.arguments[4] & 0xFFFF'FFFF, std::bit_cast<uint32_t>(1.5F));
    EXPECT_EQ(calls.arguments[5], std::bit_cast<uint64_t>(-2.5));
    EXPECT_EQ(calls.arguments[6] & 0xFF, 1);
}

TEST(external_call_lowering, host_function_without_values) {
    host_calls calls;
    executed_program program;
    create_forwarding_program(program, {});
    program.generate({shade::host_target{.call = &store_call, .context = &calls}});

    EXPECT_TRUE(program.run({}).empty());
}

TEST(external_call_lowering, host_function_that_fails) {
    host_calls calls{.must_end = true};
    executed_program program;
    create_forwarding_program(program, {});
    program.generate({shade::host_target{.call = &store_call, .context = &calls}});

    EXPECT_EQ(program.run_to_end({}), create_error(shade::execution_error_kind::external_function_failed, 12));
    //the program can be used again, because the backend does not know that it has ended
    calls.must_end = false;
    EXPECT_TRUE(program.run({}).empty());
}

TEST(external_call_lowering, call_from_the_host_inside_a_call) {
    host_calls calls{.argument_count = 1};
    executed_program program;
    create_forwarding_program(program, {.signature = {.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}}});
    const auto inner = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    function_builder builder(program.program, inner);
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    builder.block_ends.return_values({builder.integers.add(parameter, parameter)});
    program.generate({shade::host_target{.call = &store_call, .context = &calls}});
    calls.inner_program = &program;

    EXPECT_EQ(program.run({3}), std::vector<uint64_t>{40});
    EXPECT_EQ(calls.arguments, std::vector<uint64_t>{3});
}

TEST(external_call_lowering, host_functions_share_one_slot) {
    //each result is at another place in the slot, and the arguments of the call before it are still in the slot
    constexpr size_t function_count = 5;
    std::vector<host_calls> calls(function_count);
    std::vector<shade::external_target> targets;
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    function_builder builder(program.program, function);
    auto value = builder.get_parameter(block_number{0}, 0);

    for (size_t index = 0; index < function_count; index++) {
        const size_t argument_count = (index * 3 + 1) % function_count;
        calls[index] = {.argument_count = argument_count, .result = 100 + index};
        targets.emplace_back(shade::host_target{.call = &store_call, .context = &calls[index]});
        program.program.external_functions.push_back({.signature = {.parameters = std::vector(argument_count, bytecode_type::i64)}});

        if (argument_count > 0) {
            program.program.external_functions.back().signature.results = {bytecode_type::i64};
        }
    }

    for (const size_t index : {0, 1, 2, 3, 4, 2, 0}) {
        const auto results = builder.calls.call_external(shade::create_number<external_function_number>(index), std::vector(calls[index].argument_count, value));

        for (const auto result : results) {
            value = builder.integers.add(value, result);
        }
    }

    builder.block_ends.return_values({value});
    program.generate(targets);

    //the arguments are the sum of all results before the call. Function 3 has none.
    EXPECT_EQ(program.run({1000}), std::vector<uint64_t>{1000 + 100 + 101 + 102 + 104 + 102 + 100});
    EXPECT_EQ(calls[0].arguments, (std::vector<uint64_t>(1, 1509)));
    EXPECT_EQ(calls[1].arguments, (std::vector<uint64_t>(4, 1100)));
    EXPECT_EQ(calls[2].arguments, (std::vector<uint64_t>(2, 1407)));
    EXPECT_EQ(calls[4].arguments, (std::vector<uint64_t>(3, 1303)));
}

TEST(external_call_lowering, recursive_call_through_the_host_has_its_own_slot) {
    //function 0 gives its parameter to the host, which calls function 0 again with one less. The result needs the argument of the outer call.
    struct recursion {
        const executed_program *program = nullptr;
        std::vector<uint64_t> arguments_after_the_call;
    };

    const auto call_again = [](void *context, const uint64_t *arguments, uint64_t *result) {
        auto &state = *static_cast<recursion *>(context);
        *result = 0;

        if (arguments[0] > 0) {
            std::vector<uint64_t> results(1);
            (void) state.program->machine->call(function_number{0}, std::vector<uint64_t>{arguments[0] - 1}, results);
            *result = results[0];
        }

        *result += arguments[0];
        state.arguments_after_the_call.push_back(arguments[0]);

        return false;
    };

    recursion state;
    executed_program program;
    create_forwarding_program(program, {.signature = {.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}}});
    program.generate({shade::host_target{.call = call_again, .context = &state}});
    state.program = &program;

    EXPECT_EQ(program.run({4}), std::vector<uint64_t>{10});
    EXPECT_EQ(state.arguments_after_the_call, (std::vector<uint64_t>{0, 1, 2, 3, 4}));
}

TEST(external_call_lowering, error_in_a_call_from_the_host) {
    //the error skips the inner calls, and the outer one then ends with its own position
    struct inner_call {
        const executed_program *program = nullptr;
        shade::execution_result result;
    };

    const auto call_and_end = [](void *context, const uint64_t *, uint64_t *) {
        auto &state = *static_cast<inner_call *>(context);
        state.result = state.program->run_to_end({}, function_number{1});

        return state.result.kind != shade::execution_result_kind::finished;
    };

    inner_call state;
    executed_program program;
    create_forwarding_program(program, {});
    const auto inner = program.add_function({});
    function_builder builder(program.program, inner);
    builder.set_position({.file = shade::file_number{0}, .line = 20});
    builder.checks.check_divisor(builder.constants.integer(bytecode_type::i32, 0));
    builder.block_ends.return_values();
    program.generate({shade::host_target{.call = call_and_end, .context = &state}});
    state.program = &program;

    for (size_t index = 0; index < 2; index++) {
        EXPECT_EQ(program.run_to_end({}), create_error(shade::execution_error_kind::external_function_failed, 12));
        EXPECT_EQ(state.result, create_error(shade::execution_error_kind::division_by_zero, 20));
    }
}

TEST(external_call_lowering, missing_c_function_with_variable_arguments) {
    //the runtime uses a function of the host for it, which gets more arguments than the signature has
    host_calls calls{.argument_count = 3, .must_end = true};
    executed_program program;
    program.program.external_functions = {{
        .kind = external_function_kind::c_library,
        .signature = {.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}},
        .c_signature = {.parameters = {c_type::i64}, .result = c_type::i64, .has_variable_arguments = true},
        .libraries = {{.library = "a", .name = "b"}}
    }};
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    builder.set_position({.file = shade::file_number{0}, .line = 12});
    builder.block_ends.return_values(builder.calls.call_external(external_function_number{0}, {parameter, parameter, parameter}, {c_type::i64, c_type::i64}));
    program.generate({shade::host_target{.call = &store_call, .context = &calls}});

    EXPECT_EQ(program.run_to_end({7}), create_error(shade::execution_error_kind::external_function_failed, 12));
    EXPECT_EQ(calls.arguments, (std::vector<uint64_t>{7, 7, 7}));
}

TEST(external_call_lowering, c_function) {
    executed_program program;
    create_forwarding_program(program, {
        .kind = external_function_kind::c_library,
        .signature = {.parameters = {bytecode_type::i8}, .results = {bytecode_type::i8}},
        .c_signature = {.parameters = {c_type::i8}, .result = c_type::i8},
        .libraries = {{.library = "a", .name = "b"}}
    });
    program.generate({shade::c_target{.address = reinterpret_cast<uint64_t>(&return_i8)}});

    EXPECT_EQ(program.run({0xFB})[0] & 0xFF, 0xFB);
}

TEST(external_call_lowering, c_function_with_variable_arguments) {
    executed_program program;
    program.program.external_functions = {{
        .kind = external_function_kind::c_library,
        .signature = {.parameters = {bytecode_type::i32}, .results = {bytecode_type::f64}},
        .c_signature = {.parameters = {c_type::i32}, .result = c_type::f64, .has_variable_arguments = true},
        .libraries = {{.library = "a", .name = "b"}}
    }};
    const auto function = program.add_function({.results = {bytecode_type::f64}});
    function_builder builder(program.program, function);
    const auto count = builder.constants.integer(bytecode_type::i32, 2);
    const auto first = builder.constants.floating_point(bytecode_type::f64, 1.5);
    const auto second = builder.constants.floating_point(bytecode_type::f64, 2.25);
    builder.block_ends.return_values(builder.calls.call_external(external_function_number{0}, {count, first, second}, {c_type::f64, c_type::f64}));
    program.generate({shade::c_target{.address = reinterpret_cast<uint64_t>(&add_numbers)}});

    EXPECT_EQ(program.run({}), std::vector{std::bit_cast<uint64_t>(3.75)});
}

TEST(external_call_lowering, c_function_with_a_very_large_struct) {
    for (const uint64_t size : very_large_sizes) {
        for (const auto floating_point_type : {std::optional<c_type>{}, std::optional{c_type::f64}}) {
            const shade::c_struct structure{.size = size, .alignment = 8, .floating_point_type = floating_point_type};
            executed_program program;
            program.program.external_functions = {{
                .kind = external_function_kind::c_library,
                .signature = {.parameters = {bytecode_type::address, bytecode_type::address}},
                .c_signature = {.parameters = {structure}, .result = structure, .has_variable_arguments = true},
                .libraries = {{.library = "a", .name = "b"}}
            }};
            const auto function = program.add_function({.parameters = {bytecode_type::address}});
            function_builder builder(program.program, function);
            const auto address = builder.get_parameter(block_number{0}, 0);
            (void) builder.calls.call_external(external_function_number{0}, {address, address, address}, {structure});
            builder.block_ends.return_values();

            const auto &bytecode = program.program.functions[0];
            const auto signature = shade::c_call_lowering::create_signature(program.program, bytecode, bytecode.blocks[0].instructions[0]);
            ASSERT_EQ(signature.parameters.size(), 2);
            EXPECT_GT(signature.result_structure.value().size, shade::limits::maximum_slots_size);
            EXPECT_GT(signature.parameters[0].structure.value().size, shade::limits::maximum_slots_size);
            EXPECT_GT(signature.parameters[1].structure.value().size, shade::limits::maximum_slots_size);

            //a copy that is needed can never fit on the stack, so the function gives an error when it is called
            const auto copies = shade::c_call_operations::get_slot_sizes(signature).copies;
            EXPECT_TRUE(copies == 0 || copies > shade::limits::maximum_slots_size) << copies;
        }
    }
}

TEST(external_call_lowering, c_function_with_a_very_large_struct_as_result) {
    //C writes to the address, as it does for every struct that does not fit in registers. The function only writes the first 24 bytes.
    for (const uint64_t size : very_large_sizes) {
        executed_program program;
        create_forwarding_program(program, {
            .kind = external_function_kind::c_library,
            .signature = {.parameters = {bytecode_type::address}},
            .c_signature = {.result = shade::c_struct{.size = size, .alignment = 8}},
            .libraries = {{.library = "a", .name = "b"}}
        });
        program.generate({shade::c_target{.address = reinterpret_cast<uint64_t>(&create_bytes_24)}});

        bytes_24 result{};
        (void) program.run({reinterpret_cast<uint64_t>(&result)});
        EXPECT_EQ(result.v[0], 11);
        EXPECT_EQ(result.v[1], 22);
        EXPECT_EQ(result.v[2], 33);
    }
}

TEST(external_call_lowering, origin_of_a_function) {
    executed_program program;

    for (size_t index = 0; index < 3; index++) {
        function_builder(program.program, program.add_function({})).block_ends.return_values();
    }

    int32_t owner = 0;
    program.machine = shade::machine_code_generator::generate(program.program, {}, &owner);

    for (size_t index = 0; index < 3; index++) {
        const auto number = shade::create_number<function_number>(index);
        const auto &origin = shade::function_origin::get(program.machine->get_address(number));
        EXPECT_EQ(origin.owner, &owner);
        EXPECT_EQ(origin.function, number);
        EXPECT_TRUE(program.run({}, number).empty());
    }
}

TEST(external_call_lowering, number_of_targets) {
    executed_program program;
    create_forwarding_program(program, {});

    EXPECT_THROW((void) shade::machine_code_generator::generate(program.program), shade::backend_exception);
}
