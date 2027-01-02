//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_functions.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/spelling.hpp>

#include "test_failures.hpp"

namespace shade {
    namespace {
        /// Every function does this first, because only a test build knows the place of the check.
        void add_failure(runtime &runtime, std::string text) {
            auto &failures = runtime.get_host_data<test_failures>();

            if (!failures.is_running()) {
                throw std::runtime_error("This can only be used in a test.");
            }

            failures.add({.place = runtime.get_call_position(), .text = std::move(text)});
        }

        void add_text(runtime &runtime, const runtime_string text) {
            add_failure(runtime, std::string(text ? text.get_text() : spelling::variables::literal_null));
        }

        void add_difference(runtime &runtime, const runtime_string value, const runtime_string expected) {
            add_failure(runtime, value ? std::format("The value is {}, and {} was expected.", value.get_text(), expected.get_text()) : "The value is not the expected one.");
        }

        void add_equality(runtime &runtime, const runtime_string value) {
            add_failure(runtime, value ? std::format("The value is {}, and another one was expected.", value.get_text()) : "The value is the one that was not expected.");
        }

        void add_distance(runtime &runtime, const runtime_string value, const runtime_string expected, const runtime_string tolerance) {
            add_failure(runtime, std::format("The value is {}, and {} was expected, with a tolerance of {}.", value.get_text(), expected.get_text(), tolerance.get_text()));
        }
    }

    void test_functions::add(runtime &runtime) {
        runtime.add_optional_function<&add_text>("std::testing::add_text");
        runtime.add_optional_function<&add_difference>("std::testing::add_difference");
        runtime.add_optional_function<&add_equality>("std::testing::add_equality");
        runtime.add_optional_function<&add_distance>("std::testing::add_distance");
    }
} // shade
