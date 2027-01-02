//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/targets/native/machine_code_generator.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/utils/text_header.hpp>

#include "executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::execution_error_kind;
using shade::function_builder;


namespace {
    /// An address close to the end of the stack that is used now, minus a distance.
    uintptr_t get_limit(const void *local, const uintptr_t distance) {
        return reinterpret_cast<uintptr_t>(local) - distance;
    }

    /// A function that keeps calling itself on line 21, and is called by another one on line 11.
    void add_endless_recursion(executed_program &program) {
        const auto caller = program.add_function({});
        const auto endless = program.add_function({});
        function_builder caller_builder(program.program, caller);
        caller_builder.set_position({.file = shade::file_number{0}, .line = 11});
        (void) caller_builder.calls.call(endless, {});
        caller_builder.block_ends.return_values();
        function_builder builder(program.program, endless);
        builder.set_position({.file = shade::file_number{0}, .line = 21});
        (void) builder.calls.call(endless, {});
        builder.block_ends.return_values();
    }
}

TEST(machine_program, calls_that_are_too_deep) {
    const int local = 0;
    executed_program program;
    add_endless_recursion(program);
    program.generate();
    program.machine->set_stack_limit(get_limit(&local, 512 * 1024));

    EXPECT_EQ(program.run_to_end({}), create_error(execution_error_kind::calls_too_deep, 21));
}

TEST(machine_program, first_call_is_too_deep) {
    const int local = 0;
    executed_program program;
    add_endless_recursion(program);
    program.generate();
    //the function that C++ calls has no room either, and its call has no line
    program.machine->set_stack_limit(get_limit(&local, 0));

    EXPECT_EQ(program.run_to_end({}), create_error(execution_error_kind::calls_too_deep, 0));
}

TEST(machine_program, function_with_too_many_slots) {
    executed_program program;
    const auto caller = program.add_function({});
    const auto large = program.add_function({});
    function_builder caller_builder(program.program, caller);
    caller_builder.set_position({.file = shade::file_number{0}, .line = 11});
    (void) caller_builder.calls.call(large, {});
    caller_builder.block_ends.return_values();
    function_builder builder(program.program, large);
    (void) builder.add_slot(size_t{1} << 40, 8);
    builder.block_ends.return_values();
    program.generate();

    EXPECT_EQ(program.run_to_end({}), create_error(execution_error_kind::calls_too_deep, 11));
}

TEST(machine_program, largest_slot_that_is_allowed) {
    //without a limit of the thread, only the size of the slots counts
    for (const auto &[size, kind] : {std::pair{size_t{768 * 1024 - 8}, shade::execution_result_kind::finished}, std::pair{size_t{768 * 1024}, shade::execution_result_kind::runtime_error}}) {
        executed_program program;
        const auto function = program.add_function({});
        function_builder builder(program.program, function);
        (void) builder.add_slot(size, 8);
        builder.block_ends.return_values();
        program.generate();

        EXPECT_EQ(program.run_to_end({}).kind, kind) << size;
    }
}

TEST(machine_program, position_of_each_call) {
    //the check of the stack only fails in the function with a large slot
    const int local = 0;
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::boolean}});
    const auto large = program.add_function({});
    function_builder caller_builder(program.program, caller);
    const auto first = caller_builder.add_block();
    const auto second = caller_builder.add_block();
    caller_builder.block_ends.branch(caller_builder.get_parameter(block_number{0}, 0), {first, {}}, {second, {}});

    for (const auto &[block, line] : {std::pair{first, uint32_t{31}}, std::pair{second, uint32_t{32}}}) {
        caller_builder.set_block(block);
        caller_builder.set_position({.file = shade::file_number{0}, .line = line});
        (void) caller_builder.calls.call(large, {});
        caller_builder.block_ends.return_values();
    }

    function_builder builder(program.program, large);
    (void) builder.add_slot(640 * 1024, 8);
    builder.block_ends.return_values();
    program.generate();
    program.machine->set_stack_limit(get_limit(&local, 512 * 1024));

    EXPECT_EQ(program.run_to_end({1}), create_error(execution_error_kind::calls_too_deep, 31));
    EXPECT_EQ(program.run_to_end({0}), create_error(execution_error_kind::calls_too_deep, 32));
}

//see /docs/runtime/testing.md#position-of-a-check
TEST(machine_program, position_of_a_check) {
    for (const bool is_test_build : {true, false}) {
        SCOPED_TRACE(is_test_build);
        executed_program program;
        std::vector<shade::bytecode_position> positions;
        const auto caller = program.add_function({});
        const auto check = program.add_function({});
        const auto other = program.add_function({});
        program.program.is_test_build = is_test_build;
        program.program.external_functions = {{}};
        program.program.functions[1].reports_at_caller = true;
        function_builder caller_builder(program.program, caller);

        for (const auto &[function, line] : {std::pair{check, uint32_t{31}}, std::pair{check, uint32_t{32}}, std::pair{other, uint32_t{33}}, std::pair{check, uint32_t{34}}}) {
            caller_builder.set_position({.file = shade::file_number{0}, .line = line});
            (void) caller_builder.calls.call(function, {});
        }

        caller_builder.block_ends.return_values();

        for (const auto &[function, line] : {std::pair{check, uint32_t{90}}, std::pair{other, uint32_t{91}}}) {
            function_builder builder(program.program, function);
            builder.set_position({.file = shade::file_number{0}, .line = line});
            (void) builder.calls.call_external(shade::external_function_number{0}, {});
            builder.block_ends.return_values();
        }

        struct called_program {
            const executed_program &program;
            std::vector<shade::bytecode_position> &positions;
        };

        called_program context{.program = program, .positions = positions};
        const auto store_position = [](void *const address, const uint64_t *, uint64_t *) {
            const auto &called = *static_cast<called_program *>(address);
            called.positions.push_back(called.program.machine->get_call_position());

            return false;
        };
        program.generate({shade::host_target{.call = store_position, .context = &context}});
        (void) program.run({});

        const auto get_lines = [&] {
            std::vector<uint32_t> lines;

            for (const auto &position : positions) {
                lines.push_back(position.line);
            }

            return lines;
        };

        //the third function is not a check, so it does not change the address
        EXPECT_EQ(get_lines(), is_test_build ? (std::vector<uint32_t>{31, 32, 32, 34}) : (std::vector<uint32_t>{0, 0, 0, 0}));
    }
}

TEST(machine_program, wrong_number_of_values) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    builder.block_ends.return_values();
    program.generate();

    EXPECT_THROW((void) program.machine->call(function), std::invalid_argument);
}

TEST(machine_program, module_variables_and_constant_data) {
    executed_program program;
    program.program.module_variables = {{.path = "a", .size = 1, .alignment = 1}, {.path = "b", .size = 8, .alignment = 8}, {.path = "c", .size = 64, .alignment = 64}};
    program.program.constant_data = {"", "text"};
    const auto add_one = program.add_function({.results = {bytecode_type::i64, bytecode_type::address}});
    const auto get_text = program.add_function({.results = {bytecode_type::address, bytecode_type::address}});
    function_builder builder(program.program, add_one);
    const auto address = builder.constants.variable_address(shade::variable_number{1});
    const auto sum = builder.integers.add(builder.memory.load(bytecode_type::i64, address), builder.constants.integer(bytecode_type::i64, 1));
    builder.memory.store(address, sum);
    builder.block_ends.return_values({sum, builder.constants.variable_address(shade::variable_number{2})});
    function_builder text_builder(program.program, get_text);
    text_builder.block_ends.return_values({text_builder.constants.data_address(shade::data_number{0}), text_builder.constants.data_address(shade::data_number{1})});
    program.generate();
    //nothing refers to the bytecode anymore
    program.program.constant_data.clear();

    EXPECT_EQ(program.run({})[0], 1);
    EXPECT_EQ(program.run({})[0], 2);
    EXPECT_EQ(program.run({})[1] % 64, 0);

    const auto texts = program.run({}, get_text);
    EXPECT_STREQ(reinterpret_cast<const char *>(texts[0]), "");
    EXPECT_STREQ(reinterpret_cast<const char *>(texts[1]), "text");
}

TEST(machine_program, numbers_in_front_of_constant_data) {
    using namespace std::string_literals;

    executed_program program;
    program.program.constant_data = {"", "h\u00E9llo", "1234567", "a\0b"s, "12345678"};
    const uint64_t character_counts[] = {0, 5, 7, 3, 8};
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::address, bytecode_type::i64}});
    function_builder builder(program.program, function);

    //the index chooses the text
    for (size_t index = 0; index < std::size(character_counts); index++) {
        const auto found = builder.add_block();
        const auto next = builder.add_block();
        builder.block_ends.branch(builder.comparisons.equal(builder.get_parameter(block_number{0}, 0), builder.constants.integer(bytecode_type::i64, index)), {found, {}}, {next, {}});
        builder.set_block(found);
        const auto text = builder.constants.data_address(shade::create_number<shade::data_number>(index));
        const auto header = builder.constants.offset_address(text, -uint64_t{16});
        const auto count = builder.memory.load(bytecode_type::i64, header);
        builder.memory.store(header, builder.integers.add(count, builder.constants.integer(bytecode_type::i64, 1)));
        builder.block_ends.return_values({text, count});
        builder.set_block(next);
    }

    builder.block_ends.return_values({builder.constants.address(0), builder.constants.integer(bytecode_type::i64, 0)});
    program.generate();

    for (uint64_t index = 0; index < std::size(character_counts); index++) {
        const auto &expected = program.program.constant_data[index];
        const auto first = program.run({index});
        EXPECT_EQ(first[0] % 8, 0);
        EXPECT_EQ(first[1], uint64_t{1} << 62);
        //the generated code can change the count, which changes nothing else
        EXPECT_EQ(program.run({index})[1], (uint64_t{1} << 62) + 1);
        EXPECT_EQ(shade::text_header::find(first[0])->character_count, character_counts[index]);
        EXPECT_EQ(std::string(reinterpret_cast<const char *>(first[0]), expected.length() + 1), expected + "\0"s);
    }
}

TEST(machine_program, constant_data_must_be_valid) {
    executed_program program;
    program.program.constant_data = {"a", "\xFF"};

    EXPECT_THROW((void) shade::machine_code_generator::generate(program.program), shade::backend_exception);
}

TEST(machine_program, programs_share_nothing) {
    executed_program programs[2];

    for (auto &program : programs) {
        program.program.module_variables = {{.path = "a", .size = 4, .alignment = 4}};
        const auto function = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
        function_builder builder(program.program, function);
        const auto address = builder.constants.variable_address(shade::variable_number{0});
        const auto old_value = builder.memory.load(bytecode_type::i32, address);
        builder.memory.store(address, builder.get_parameter(block_number{0}, 0));
        builder.block_ends.return_values({old_value});
        program.generate();
    }

    (void) programs[0].run({5});

    EXPECT_EQ(programs[1].run({6})[0], 0);
    EXPECT_EQ(programs[0].run({0})[0], 5);
}
