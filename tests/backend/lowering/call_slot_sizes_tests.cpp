//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/execution_error.hpp>
#include <compiler/backend/external_target.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::c_type;
using shade::external_function_number;
using shade::function_builder;

namespace {
    /// An address close to the end of the stack during the last call.
    uint64_t last_stack_address = 0;

    /// Called as a C function. It ignores its arguments, which every platform allows.
    void store_stack_address() {
        const volatile int local = 0;
        last_stack_address = reinterpret_cast<uint64_t>(&local);
    }

    bool ignore_call(void *, const uint64_t *, uint64_t *) {
        return false;
    }

    shade::external_function create_c_function(const std::vector<shade::c_value_type> &parameters) {
        shade::external_function function{.kind = shade::external_function_kind::c_library, .c_signature = {.parameters = parameters}, .libraries = {{.library = "a", .name = "b"}}};

        for (const auto &parameter : parameters) {
            function.signature.parameters.push_back(parameter.is_struct() ? bytecode_type::address : bytecode_type::i64);
        }

        return function;
    }

    /// How much of the stack a function uses in which `add_call` is repeated. External function 0 gets the parameters, and function 1 has 40 of them.
    uint64_t get_stack_size(const std::vector<shade::c_value_type> &parameters, const size_t call_count, const std::function<void(function_builder &)> &add_call) {
        const int local = 0;
        executed_program program;
        program.program.external_functions = {create_c_function(parameters)};
        const auto function = program.add_function({});
        const auto callee = program.add_function({.parameters = std::vector(40, bytecode_type::i64)});
        program.program.signatures = {{.parameters = std::vector(40, bytecode_type::i64), .has_object = true}};
        function_builder builder(program.program, function);
        //the memory for a struct
        (void) builder.add_slot(32, 8);

        for (size_t index = 0; index < call_count; index++) {
            add_call(builder);
        }

        builder.block_ends.return_values();
        function_builder callee_builder(program.program, callee);
        const auto structure = callee_builder.constants.slot_address(callee_builder.add_slot(32, 8));
        std::vector<shade::register_number> arguments;

        for (const auto type : program.program.external_functions[0].signature.parameters) {
            arguments.push_back(type == bytecode_type::address ? structure : callee_builder.constants.integer(type, 0));
        }

        (void) callee_builder.calls.call_external(external_function_number{0}, arguments);
        callee_builder.block_ends.return_values();
        program.generate({shade::c_target{.address = reinterpret_cast<uint64_t>(&store_stack_address)}});
        EXPECT_TRUE(program.run({}).empty());

        return reinterpret_cast<uint64_t>(&local) - last_stack_address;
    }

    void expect_same_stack_size(const std::vector<shade::c_value_type> &parameters, const std::function<void(function_builder &)> &add_call) {
        //the function with more calls can save a few more registers, but a place of 8 bytes for each call would take 1584 bytes more
        constexpr uint64_t register_size = 128;
        EXPECT_LE(get_stack_size(parameters, 200, add_call), get_stack_size(parameters, 2, add_call) + register_size);
    }

    void add_c_call(function_builder &builder, const std::vector<shade::c_value_type> &parameters) {
        const auto structure = builder.constants.slot_address(shade::slot_number{0});
        const auto number = builder.constants.integer(bytecode_type::i64, 0);
        std::vector<shade::register_number> arguments;

        for (const auto &parameter : parameters) {
            arguments.push_back(parameter.is_struct() ? structure : number);
        }

        (void) builder.calls.call_external(external_function_number{0}, arguments);
    }
}

TEST(call_slot_sizes, number_of_calls_does_not_change_the_size) {
    const std::vector numbers(32, shade::c_value_type(c_type::i64));
    //a copy is needed for the first size on ARM64, and for the second one on x64
    const std::vector<shade::c_value_type> structs = {shade::c_struct{.size = 7, .alignment = 1}, shade::c_struct{.size = 17, .alignment = 1}, shade::c_struct{.size = 24, .alignment = 8}};

    expect_same_stack_size(numbers, [&](function_builder &builder) { add_c_call(builder, numbers); });
    expect_same_stack_size(structs, [&](function_builder &builder) { add_c_call(builder, structs); });
    expect_same_stack_size({}, [](function_builder &builder) { (void) builder.calls.call(shade::function_number{1}, std::vector(40, builder.constants.integer(bytecode_type::i64, 0))); });
    expect_same_stack_size({}, [](function_builder &builder) {
        std::vector arguments(40, builder.constants.integer(bytecode_type::i64, 0));
        arguments.push_back(builder.constants.address(0));
        (void) builder.calls.call_address(builder.constants.function_address(shade::function_number{1}), shade::signature_number{0}, arguments);
    });
}

TEST(call_slot_sizes, slots_count_in_the_check_of_the_stack) {
    //8 bytes for each argument, so about 160 KiB
    constexpr size_t argument_count = 20'000;

    for (const bool is_host_call : {false, true}) {
        const int local = 0;
        executed_program program;
        const auto caller = program.add_function({});
        const auto function = program.add_function({});
        const shade::function_signature signature{.parameters = std::vector(argument_count, bytecode_type::i64)};
        const auto callee = program.add_function(signature);
        program.program.external_functions = {{.signature = signature}};
        function_builder caller_builder(program.program, caller);
        caller_builder.set_position({.file = shade::file_number{0}, .line = 11});
        (void) caller_builder.calls.call(function, {});
        caller_builder.block_ends.return_values();
        function_builder builder(program.program, function);
        const std::vector arguments(argument_count, builder.constants.integer(bytecode_type::i64, 0));

        if (is_host_call) {
            (void) builder.calls.call_external(external_function_number{0}, arguments);
        } else {
            (void) builder.calls.call(callee, arguments);
        }

        builder.block_ends.return_values();
        function_builder(program.program, callee).block_ends.return_values();
        program.generate({shade::host_target{.call = &ignore_call}});

        //128 KiB stays free, so the first limit leaves 128 KiB for the function, and the second one 256 KiB
        program.machine->set_stack_limit(reinterpret_cast<uintptr_t>(&local) - 256 * 1024);
        EXPECT_EQ(program.run_to_end({}), create_error(shade::execution_error_kind::calls_too_deep, 11)) << is_host_call;
        program.machine->set_stack_limit(reinterpret_cast<uintptr_t>(&local) - 384 * 1024);
        EXPECT_EQ(program.run_to_end({}), shade::execution_result{}) << is_host_call;
    }
}
