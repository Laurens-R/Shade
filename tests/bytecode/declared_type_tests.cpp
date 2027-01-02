//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/declared_type.hpp>

using shade::declared_type;

TEST(declared_type, innermost_name) {
    const std::vector<std::pair<std::string_view, std::string_view>> names = {
        {"i32", "i32"}, {"string", "string"}, {"", ""}, {"]", "]"}, {"()", ""},
        {"m::point", "m::point"}, {"const ref m::point", "m::point"}, {"owned ref box<i32[]>", "box<i32[]>"}, {"ptr ptr point", "point"}, {"const ptr point", "point"},
        {"point[]", "point"}, {"owned point[2][][3]", "point"}, {"box<ref func() -> i32>[2]", "box<ref func() -> i32>"},
        {"owned (ref point)[]", "point"}, {"owned const (const ref point)[2][]", "point"}, {"owned (ptr ptr point)[]", "point"}, {"owned (point[])[]", "point"}, {"owned ((ref point)[])[2]", "point"},
        {"ref func()", "func()"}, {"owned ref func(i32) -> bool", "func(i32) -> bool"}, {"func(point[]) -> point[]", "func(point[]) -> point[]"},
        //brackets after a return type belong to that type
        {"ref func() -> point[]", "func() -> point[]"}, {"ref func()[2]", "func()"}, {"owned ref func(ref func())[]", "func(ref func())"},
        {"(ref func() -> point[])[2][]", "func() -> point[]"}, {"owned (ref func(i32) -> i32)[]", "func(i32) -> i32"}, {"owned ((owned ref func() -> string)[])[]", "func() -> string"}
    };

    for (const auto &[type, name] : names) {
        SCOPED_TRACE(type);
        EXPECT_EQ(declared_type::get_innermost_name(type), name);
    }
}
