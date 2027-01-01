//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>

#include "compiled_source.hpp"

using shade::reference;
using shade::runtime;

namespace {
    enum class direction : int8_t { down = -1, up = 1 };

    struct entry {
        int64_t depth;
        direction next;
        std::array<double, 2> numbers;
    };

    /// Calls the program again with a changed copy, until the deepest level has been reached.
    entry go_deeper(runtime &owner, entry value, const reference<entry> deepest) {
        value.depth++;
        value.numbers[1] += value.numbers[0];

        return owner.find_function<entry(entry, reference<entry>)>("visit").value()(value, deepest);
    }
}

TEST(host_struct_programs, structs_go_through_several_levels) {
    runtime runtime;
    runtime.add_struct<entry>("entry").field<&entry::depth>("depth").field<&entry::next>("next").field<&entry::numbers>("numbers");
    runtime.add_enum<direction>("direction");
    runtime.add_function<&go_deeper>("go_deeper");

    ASSERT_TRUE(runtime.load(compile_source(R"(
enum i8 direction { down = -1, up = 1 }
struct entry { i64 depth; direction next = direction::up; f64[2] numbers; }

@external_host
func go_deeper(entry value, ref entry deepest) -> entry;

@preserve func visit(entry value, ref entry deepest) -> entry {
    if (value.depth == 10) {
        deepest = value;
        value.next = direction::down;
        return value;
    }

    entry result = go_deeper(value, deepest);
    //the copy of this level has not changed
    result.numbers[0] += f64(value.depth);

    return result;
}

func main() {
    entry deepest;
    entry result = go_deeper({ depth = 0, numbers = { 1.5, 0.0 } }, deepest);

    if (deepest.depth != 10 || deepest.next != direction::up || deepest.numbers[0] != 1.5 || deepest.numbers[1] != 15.0) { exit 1; }
    if (result.next != direction::down || result.numbers[1] != 15.0) { exit 2; }
    exit i32(result.numbers[0] * 2.0);
}
)")).has_value());
    //1.5, and the levels 1 to 9
    EXPECT_EQ(runtime.run().value(), 93);
}
