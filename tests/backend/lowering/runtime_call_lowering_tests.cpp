//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/runtime_function_table.hpp>
#include <compiler/backend/targets/native/machine_code_generator.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/bytecode/source_origin.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::runtime_function;

namespace {
    using received_values = std::vector<uint64_t>;

    uint64_t allocate(received_values *const values, const uint64_t size, const uint64_t origin) {
        values->append_range(received_values{size, origin});

        return 0x1122'3344'5566'7788;
    }

    void add_released(received_values *const values, const uint64_t address, const uint64_t step_function, const uint64_t step_count) {
        values->append_range(received_values{address, step_function, step_count});
    }

    /// Calls `allocate`, passes the result on to `add_released`, and returns it.
    void create_program(executed_program &program) {
        const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::address}});
        function_builder builder(program.program, function);
        builder.set_position({.file = shade::file_number{0}, .line = 12});
        const auto size = builder.get_parameter(block_number{0}, 0);
        const auto address = builder.calls.call_runtime(runtime_function::allocate, {size}).front();
        builder.calls.call_runtime(runtime_function::add_released, {address, builder.constants.address(5), size});
        builder.block_ends.return_values({address});
    }
}

TEST(runtime_call_lowering, arguments_and_result) {
    received_values values;
    shade::runtime_function_table table{.context = &values};
    table.addresses[static_cast<size_t>(runtime_function::allocate)] = reinterpret_cast<uint64_t>(&allocate);
    table.addresses[static_cast<size_t>(runtime_function::add_released)] = reinterpret_cast<uint64_t>(&add_released);

    executed_program program;
    create_program(program);
    program.generate({}, table);

    EXPECT_EQ(program.run({24}), received_values{0x1122'3344'5566'7788});
    //the position is only for `allocate`
    EXPECT_EQ(values, (received_values{24, shade::source_origin::pack({.file = shade::file_number{0}, .line = 12}), 0x1122'3344'5566'7788, 5, 24}));
}

TEST(runtime_call_lowering, functions_are_missing) {
    executed_program program;
    create_program(program);

    EXPECT_THROW((void) shade::machine_code_generator::generate(program.program), shade::backend_exception);
}

TEST(runtime_call_lowering, every_function_has_its_own_adapter) {
    //each function gets its own arguments, and those of the call before it are not needed anymore
    struct counted_calls {
        std::vector<uint64_t> values;
        uint64_t next_address = 0x1000;
    };

    const auto allocate_array = [](counted_calls *const calls, const uint64_t length, const uint64_t size, const uint64_t origin) -> uint64_t {
        calls->values.append_range(received_values{length, size, origin});
        return calls->next_address += 0x1000;
    };
    const auto free_block = [](counted_calls *const calls, const uint64_t address) { calls->values.push_back(address); };
    const auto get_first_released = [](counted_calls *const calls) -> uint64_t { return calls->next_address; };
    const auto end_watch = [](counted_calls *const calls, const uint64_t place) -> uint64_t {
        calls->values.push_back(place);
        return place == 7 ? 1 : 0;
    };

    counted_calls calls;
    shade::runtime_function_table table{.context = &calls};
    table.addresses[static_cast<size_t>(runtime_function::allocate_array)] = reinterpret_cast<uint64_t>(+allocate_array);
    table.addresses[static_cast<size_t>(runtime_function::free_block)] = reinterpret_cast<uint64_t>(+free_block);
    table.addresses[static_cast<size_t>(runtime_function::get_first_released)] = reinterpret_cast<uint64_t>(+get_first_released);
    table.addresses[static_cast<size_t>(runtime_function::end_watch)] = reinterpret_cast<uint64_t>(+end_watch);

    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address}, .results = {bytecode_type::boolean, bytecode_type::address}});
    function_builder builder(program.program, function);
    const auto place = builder.get_parameter(block_number{0}, 0);

    for (const uint32_t line : {21, 22}) {
        builder.set_position({.file = shade::file_number{0}, .line = line});
        const auto array = builder.calls.call_runtime(runtime_function::allocate_array, {builder.constants.integer(bytecode_type::i64, line), builder.constants.integer(bytecode_type::i64, 8)}).front();
        builder.calls.call_runtime(runtime_function::free_block, {array});
    }

    const auto exists = builder.calls.call_runtime(runtime_function::end_watch, {place}).front();
    builder.block_ends.return_values({exists, builder.calls.call_runtime(runtime_function::get_first_released, {}).front()});
    program.generate({}, table);
    const auto get_origin = [](const uint32_t line) { return shade::source_origin::pack({.file = shade::file_number{0}, .line = line}); };

    for (const uint64_t argument : {7, 8}) {
        calls = {};
        const auto results = program.run({argument});
        EXPECT_EQ(results[0] & 1, argument == 7 ? 1 : 0);
        EXPECT_EQ(results[1], 0x3000);
        EXPECT_EQ(calls.values, (received_values{21, 8, get_origin(21), 0x2000, 22, 8, get_origin(22), 0x3000, argument}));
    }
}
