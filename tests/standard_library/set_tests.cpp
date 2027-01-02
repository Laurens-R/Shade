//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "standard_program.hpp"

//everything else is tested in `lib/std/shade/tests/set_tests.shade`. These errors would end the other tests there.

namespace {
    /// The position of the error is in `set.shade`, so only the texts are compared.
    void expect_set_error(const std::string_view statements, const std::string_view kind, const std::string_view error) {
        const auto source = "import \"$lib/std/set.shade\";\n" + std::string(statements);
        SCOPED_TRACE(source);

        for (const bool is_debug_build : {true, false}) {
            const auto description = describe_standard_run(source, is_debug_build);
            EXPECT_TRUE(description.starts_with(kind)) << description;
            EXPECT_TRUE(description.contains(error)) << description;
        }
    }
}

TEST(standard_set, null_as_a_key) {
    for (const std::string_view method : {"add", "remove", "has"}) {
        expect_set_error("std::collections::set<string> names;\nstring name;\nnames." + std::string(method) + "(name);", "runtime error: ", "A value that is null is used.");
    }
}

TEST(standard_set, struct_as_a_key) {
    expect_set_error("struct point { i32 x; }\nstd::collections::set<point> points;\npoints.add(point());", "compile errors:\n4:", "This operator cannot be used with the type `point`");
}

TEST(standard_set, copy) {
    expect_set_error("std::collections::set<i32> a;\nstd::collections::set<i32> b = a;", "compile errors:\n3:", "cannot be copied. Use `<-` to move it.");
}

TEST(standard_set, not_a_number_as_a_key) {
    const auto source = add_conditions("import \"$lib/std/set.shade\";\nf64 zero = 0.0;\nconst f64 not_a_number = zero / zero;\nstd::collections::set<f64> numbers;\nconst bool is_added = numbers.add(not_a_number);\nconst bool is_added_again = numbers.add(not_a_number);", {
        "is_added",
        "is_added_again",
        "!numbers.has(not_a_number)",
        "!numbers.remove(not_a_number)",
        "numbers.get_size() == 2"
    });
    expect_standard_run(source, all_conditions_hold);
}
