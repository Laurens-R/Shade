//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;

namespace {
    /// Calls function 1 through its address.
    std::string call_function(const shade::function_signature &called, const shade::function_signature &expected) {
        return simplify_value(bytecode_type::address, bytecode_type::address, [&](built_function &test) {
            test.program.functions.push_back({.name = "called", .signature = called});
            test.program.signatures.push_back(expected);
            std::vector<shade::register_number> arguments(expected.get_argument_types().size(), test.parameter(0));

            if (expected.has_object) {
                arguments.back() = test.parameter(1);
            }

            return test.builder.calls.call_address(test.builder.constants.function_address(shade::function_number{1}), shade::signature_number{0}, arguments)[0];
        });
    }

    const shade::function_signature without_object = {.parameters = {bytecode_type::address}, .results = {bytecode_type::address}};
    const shade::function_signature with_object = {.parameters = {bytecode_type::address}, .results = {bytecode_type::address}, .has_object = true};
}

TEST(known_call_simplifier, object_is_only_passed_if_the_function_has_it) {
    EXPECT_EQ(call_function(with_object, with_object), "%2 = call 1, %0, %1 at 0:12\nreturn %2\n");
    EXPECT_EQ(call_function(without_object, with_object), "%2 = call 1, %0 at 0:12\nreturn %2\n");
    EXPECT_EQ(call_function(without_object, without_object), "%2 = call 1, %0 at 0:12\nreturn %2\n");
}

TEST(known_call_simplifier, function_that_does_not_fit_stays) {
    EXPECT_EQ(call_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::address}}, without_object), "%2 = function_address 1\n%3 = call_address 0, %2, %0 at 0:12\nreturn %3\n");
}

TEST(known_call_simplifier, unknown_address_stays) {
    EXPECT_EQ(simplify_value(bytecode_type::address, bytecode_type::address, [](built_function &test) {
        test.program.signatures.push_back(without_object);

        return test.builder.calls.call_address(test.parameter(0), shade::signature_number{0}, {test.parameter(1)})[0];
    }), "%2 = call_address 0, %0, %1 at 0:12\nreturn %2\n");
}
