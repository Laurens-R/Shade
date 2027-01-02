//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/bytecode_optimizer.hpp>
#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <compiler/frontend/optimize/unused/unused_code_remover.hpp>
#include <compiler/frontend/optimize/unused/unused_data_remover.hpp>
#include <compiler/frontend/optimize/unused/unused_variable_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/emit/emitted_source.hpp>

using shade::bytecode_type;
using shade::variable_number;

namespace {
    using names = std::vector<std::string>;

    names get_variables(const shade::bytecode_program &program) {
        names result;

        for (const auto &variable : program.module_variables) {
            result.push_back(variable.path);
        }

        return result;
    }

    /// An optimized program.
    struct optimized_source : emitted_source {
        explicit optimized_source(const std::string_view source) : emitted_source(source) {
            shade::bytecode_optimizer::optimize(program);
            EXPECT_EQ(shade::bytecode_verifier::find_error(program).value_or(""), "");
        }
    };

    /// The variables that are left of a program that can call the host.
    names get_remaining_variables(const std::string_view source) {
        return get_variables(optimized_source("@external_host func next() -> i32; @external_host func note(); @external_host func use(ref i32 a);\n" + std::string(source)).program);
    }

    /// As many variables as this, of which each is only used to calculate the next one. The calls make sure that each is read from memory.
    size_t count_variables_after_chain(const size_t count) {
        std::string source = "i32 a0 = next(); note();";

        for (size_t index = 1; index < count; ++index) {
            source += std::format("i32 a{} = a{} + 1; note();", index, index - 1);
        }

        return get_remaining_variables(source).size();
    }
}

TEST(unused_variable_remover, every_way_to_write) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    test.program.module_variables = {{.path = "unused", .size = 16, .alignment = 8}, {.path = "used", .size = 8, .alignment = 8}};
    auto &builder = test.builder;
    const auto unused = builder.constants.variable_address(variable_number{0});
    const auto used = builder.constants.variable_address(variable_number{1});
    const auto size = builder.constants.integer(bytecode_type::i64, 16);
    builder.memory.clear_memory(unused, size);
    builder.memory.copy_memory(unused, test.parameter(0), size);
    builder.memory.store(builder.constants.offset_address(unused, 8), test.parameter(1));
    builder.memory.store(builder.constants.element_address(unused, test.parameter(1), 8), test.parameter(1));
    builder.memory.store(used, test.parameter(1));
    builder.block_ends.return_values();

    //another function reads the second variable
    const auto other = shade::function_builder::add_function(test.program, "other", {.results = {bytecode_type::i64}});
    shade::function_builder reading(test.program, other);
    reading.block_ends.return_values({reading.memory.load(bytecode_type::i64, reading.constants.variable_address(variable_number{1}))});

    EXPECT_EQ(shade::unused_variable_remover::run(test.program), (std::vector{shade::function_number{0}}));
    EXPECT_TRUE(shade::unused_variable_remover::run(test.program).empty());
    shade::unused_code_remover::run(test.function());
    shade::function_rewriter::renumber(test.function());
    shade::unused_data_remover::run(test.program);

    //the variable that is left has another number in both functions
    EXPECT_EQ(get_variables(test.program), names{"used"});
    EXPECT_EQ(test.function().blocks[0].instructions.size(), 3);
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 0);
    EXPECT_EQ(test.program.functions[1].blocks[0].instructions[0].reference, 0);
    EXPECT_EQ(shade::bytecode_verifier::find_error(test.program).value_or(""), "");
}

TEST(unused_variable_remover, address_that_is_known_somewhere_else_stays) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::address}});
    test.set_position();
    auto &builder = test.builder;
    std::vector<shade::register_number> addresses;

    for (const std::string path : {"stored", "passed", "copied", "returned", "argument", "chosen", "compared"}) {
        addresses.push_back(builder.constants.variable_address(shade::create_number<variable_number>(test.program.module_variables.size())));
        test.program.module_variables.push_back({.path = path, .size = 8, .alignment = 8});
    }

    const auto zero = builder.constants.integer(bytecode_type::i64, 0);

    for (const auto address : addresses) {
        builder.memory.store(address, zero);
    }

    builder.memory.store(test.parameter(0), addresses[0]);
    builder.calls.call_runtime(shade::runtime_function::free_block, {builder.constants.offset_address(addresses[1], 0)});
    builder.memory.copy_memory(test.parameter(0), addresses[2], builder.constants.integer(bytecode_type::i64, 8));
    const auto is_same = builder.comparisons.equal(addresses[6], test.parameter(0));
    builder.memory.store(builder.comparisons.select(is_same, addresses[5], test.parameter(0)), zero);
    const auto next_block = builder.add_block({bytecode_type::address});
    builder.block_ends.jump(next_block, {addresses[4]});
    builder.set_block(next_block);
    builder.memory.store(builder.get_parameter(next_block, 0), zero);
    builder.block_ends.return_values({addresses[3]});
    EXPECT_EQ(test.find_error(), "");

    EXPECT_TRUE(shade::unused_variable_remover::run(test.program).empty());
}

TEST(unused_variable_remover, variables_of_a_program) {
    //only written, also in a function and as a part
    EXPECT_EQ(get_remaining_variables("i32 a; a = next(); a = 5;"), names{});
    EXPECT_EQ(get_remaining_variables("i32 a; i32[4] b; func set(i32 n) { a = n; b[n] = n; note(); } set(1); set(2); set(next());"), names{});
    EXPECT_EQ(get_remaining_variables("struct point { i32 x; i32 y; } point p; point q = { x = next(), y = 2 }; p = q; p.y = next();"), names{});
    //it is read to calculate its own value
    EXPECT_EQ(get_remaining_variables("i32 a; i32 b; @preserve func add() { a += next(); b = next(); }"), names{"a"});
    //the value before it is known, so nothing reads the variable
    EXPECT_EQ(get_remaining_variables("i32 a; a += next();"), names{});
    //read in another function
    EXPECT_EQ(get_remaining_variables("i32 a; i32 b; @preserve func get() -> i32 { return b; } a = next(); b = next();"), names{"b"});
    //the function that reads it has no use
    EXPECT_EQ(get_remaining_variables("i32 a; func get() -> i32 { return a; } a = next();"), names{});
    //the host can read it in a call, or through an address that is stored
    EXPECT_EQ(get_remaining_variables("i32 a; i32 b; a = next(); b = next(); use(b);"), names{"b"});
    EXPECT_EQ(get_remaining_variables("struct box { ref i32 r; } @preserve func set(ref box b) { b.r := a; } i32 a; i32 b; a = next(); b = next();"), names{"a"});
    //the end function releases it
    EXPECT_EQ(get_remaining_variables("string s; i32 a; s = string(next()); a = next();"), names{"s"});
}

TEST(unused_variable_remover, variable_that_is_only_used_for_another_one) {
    constexpr size_t rounds = shade::limits::maximum_unused_removal_rounds;

    EXPECT_EQ(count_variables_after_chain(2), 0);
    EXPECT_EQ(count_variables_after_chain(rounds), 0);
    //one round more than there are, so the first variable stays
    EXPECT_EQ(count_variables_after_chain(rounds + 1), 1);
}

//the last use of a function is in the value of the variable
TEST(unused_variable_remover, function_that_is_only_used_for_the_variable) {
    const optimized_source source("@external_host func note(); func own() { note(); } ref func() f := own; i32 a = 1;");

    EXPECT_EQ(get_variables(source.program), names{});
    EXPECT_EQ(source.describe("own"), "<no function>");
}

TEST(unused_variable_remover, calls_and_checks_stay) {
    const optimized_source source("@external_host func next() -> i32;\ni32 a; i32[4] b;\na = next();\na = 10 / next();\nb[next()] = 1;");

    EXPECT_EQ(get_variables(source.program), names{});
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = call_external 0 at 0:3
    %1 = call_external 0 at 0:4
    check_divisor i32 %1 at 0:4
    %2 = call_external 0 at 0:5
    %3 = extend_signed i64 %2
    %4 = constant i64 4
    check_bounds %3, %4 at 0:5
    return
)");
}
