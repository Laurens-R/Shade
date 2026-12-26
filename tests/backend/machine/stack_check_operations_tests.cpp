//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <optional>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/machine_code.hpp>

using shade::machine_type;

namespace {
    /// A function with a check, which is called by another one.
    struct checked_code {
        shade::execution_state execution;
        shade::machine_code code{execution};
        shade::machine_function checked = code.functions.create_function({.parameters = {machine_type::i64}});
        shade::machine_function caller = code.functions.create_function({.parameters = {machine_type::i64}});
        shade::machine_label after_call = code.control.create_label();
        std::optional<shade::executable_code> executable;

        explicit checked_code(const shade::stack_check &check) {
            const auto result = code.functions.begin_function(checked, check);
            const auto value = code.values.create_register(machine_type::i64);
            code.values.constant(value, 1);
            code.values.store(result[0], 0, value);
            code.functions.return_values({});
            code.functions.end_function();

            const auto parameters = code.functions.begin_function(caller);
            code.functions.call(checked, parameters, {});
            code.control.place_label(after_call);
            code.functions.return_values({});
            code.functions.end_function();
            executable.emplace(code.finish());
        }

        /// Whether the body of the function has run.
        bool run() {
            uint64_t has_run = 0;
            executable->run(code.get_address(caller), reinterpret_cast<uint64_t>(&has_run), 0, 0);

            return has_run == 1;
        }
    };
}

TEST(stack_check_operations, continues_if_there_is_room) {
    checked_code code({.reason = 4});

    EXPECT_TRUE(code.run());
    EXPECT_EQ(code.execution.reason, 0);
}

TEST(stack_check_operations, leaves_below_the_limit) {
    //a local variable is close to the current end of the stack
    const int local = 0;
    const auto stack_address = reinterpret_cast<uint64_t>(&local);

    checked_code code({.reason = 4});
    code.execution.stack_limit = stack_address + 65536;

    EXPECT_FALSE(code.run());
    EXPECT_EQ(code.execution.reason, 4);
    //`asmjit` can place instructions between the call and the label
    EXPECT_LE(code.execution.detail, code.code.get_address(code.after_call));
    EXPECT_GT(code.execution.detail, code.code.get_address(code.caller));
}

TEST(stack_check_operations, counts_the_size_of_the_function) {
    //a local variable is close to the current end of the stack
    const int local = 0;
    const auto stack_address = reinterpret_cast<uint64_t>(&local);

    checked_code small({.reason = 4, .size = 1024});
    small.execution.stack_limit = stack_address - 65536;
    EXPECT_TRUE(small.run());

    checked_code large({.reason = 4, .size = 4 * 1024 * 1024});
    large.execution.stack_limit = stack_address - 65536;
    EXPECT_FALSE(large.run());
    EXPECT_EQ(large.execution.reason, 4);
}

TEST(stack_check_operations, can_always_leave) {
    checked_code code({.reason = 4, .always_fails = true});

    EXPECT_FALSE(code.run());
    EXPECT_EQ(code.execution.reason, 4);
}
