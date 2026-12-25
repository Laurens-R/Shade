//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/external_function.hpp>

#include "emitted_source.hpp"

using shade::external_function_kind;

namespace {
    /// The names of all function types for the host.
    std::vector<std::string> get_names(const std::string_view text) {
        SCOPED_TRACE(text);
        const emitted_source source(text);
        std::vector<std::string> names;

        for (const auto &[name, function] : source.program.function_types) {
            names.push_back(name);
            EXPECT_EQ(source.program.functions[shade::get_index(function)].name, "<host " + name + ">");
        }

        //the functions around it are only there if there is a type
        EXPECT_EQ(source.program.release_host_value_function.has_value(), !names.empty());
        const auto is_for_a_value = [](const external_function_kind kind) { return kind == external_function_kind::host_value_call || kind == external_function_kind::host_value_release; };
        EXPECT_EQ(std::ranges::count_if(source.program.external_functions, is_for_a_value, &shade::external_function::kind), names.empty() ? 0 : names.size() + 1);

        return names;
    }

    using names = std::vector<std::string>;
}

TEST(host_value_emitter, call) {
    const emitted_source source("@external_host\nfunc draw(ref func(i32, string) -> bool f);");

    EXPECT_EQ(source.describe("<host func(i32, string) -> bool>"), R"(function 3 "<host func(i32, string) -> bool>" (i32, address, i64, object) -> bool, reports at the caller

  block 0 (%0: i32, %1: address, %2: i64, %3: address):
    %4 = call_external 1, %3, %0, %1, %2 at 0:0
    return %4
)");
    ASSERT_EQ(source.program.external_functions.size(), 3);
    const auto &external = source.program.external_functions[1];
    EXPECT_EQ(external.kind, external_function_kind::host_value_call);
    EXPECT_EQ(external.declaration.get_text(), "call a value of the host(i32, string)");
    EXPECT_EQ(external.declaration.return_type, "bool");
}

TEST(host_value_emitter, results) {
    //the address for the result is an ordinary parameter, so the object still comes first for the runtime
    const emitted_source memory("struct point { i32 x; i32 y; }\n@external_host\nfunc draw(ref func(point) -> point f);");
    EXPECT_EQ(memory.describe_code("<host func(point) -> point>"), R"(  block 0 (%0: address, %1: address, %2: address):
    call_external 1, %2, %0, %1 at 0:0
    return
)");
    const emitted_source registers("@external_host\nfunc draw(ref func() -> owned ref func() f);");
    EXPECT_EQ(registers.describe_code("<host func() -> owned ref func()>"), R"(  block 0 (%0: address):
    %1, %2 = call_external 1, %0 at 0:0
    return %1, %2
)");
    EXPECT_EQ(registers.describe_code("<host func()>"), R"(  block 0 (%0: address):
    call_external 2, %0 at 0:0
    return
)");
}

TEST(host_value_emitter, enum_as_a_result_is_checked) {
    const emitted_source source("enum u8 color { red, green = 5 }\n@external_host\nfunc draw(ref func(color) -> color f, ref func() -> color[2] g, ref func() -> ref color h);");

    EXPECT_EQ(source.describe_code("<host func(color) -> color>"), R"(  block 0 (%0: i8, %1: address):
    %2 = call_external 1, %1, %0 at 0:0
    %3 = constant i8 0
    %4 = equal i8 %2, %3
    branch %4, block 1(%4), block 2

  block 1 (%5: bool):
    check %5, no_enum_name at 0:0
    return %2

  block 2:
    %6 = constant i8 5
    %7 = equal i8 %2, %6
    jump block 1(%7)
)");
    //the same as for an array or reference that a function of the host returns
    EXPECT_EQ(source.describe_code("<host func() -> color[2]>").find("check"), std::string::npos);
    EXPECT_EQ(source.describe_code("<host func() -> ref color>").find("check"), std::string::npos);
}

TEST(host_value_emitter, release) {
    const emitted_source source("@external_host\nfunc draw(ref func() f);");

    EXPECT_EQ(source.describe("release a value of the host"), R"(function 4 "release a value of the host" (address, i64), reports at the caller

  block 0 (%0: address, %1: i64):
    call_external 2, %0 at 0:0
    return
)");
    EXPECT_EQ(source.program.external_functions[2].kind, external_function_kind::host_value_release);
}

TEST(host_value_emitter, where_the_host_can_use_a_type) {
    EXPECT_EQ(get_names("@external_host\nfunc f(ref func(i8) a) -> ref func(i16);"), (names{"func(i8)", "func(i16)"}));
    EXPECT_EQ(get_names("func f(ref func(i8) a) -> owned ref func(i16) { return null; }"), (names{"func(i8)", "func(i16)"}));
    EXPECT_EQ(get_names("struct s { ref func(i8) a; owned (ref func(i16))[] b; i32 x; constructor(ref func(i32)[2] f) { x = 1; } }"), (names{"func(i8)", "func(i16)", "func(i32)"}));
    EXPECT_EQ(get_names("struct box<T> { ref func(T) -> T f; } func test(box<i8> a, box<string> b) { }"), (names{"func(i8) -> i8", "func(string) -> string"}));
    //inside another function type, at any depth
    EXPECT_EQ(get_names("func f(ref func(ref func(owned ref func(i8))[2]) -> ref func() -> i32 a) { }"), (names{"func(ref func(owned ref func(i8))[2]) -> ref func() -> i32", "func(owned ref func(i8))", "func(i8)", "func() -> i32"}));
}

TEST(host_value_emitter, each_type_once) {
    //the modifiers of the value play no part, and neither does a `const` that the caller does not notice
    EXPECT_EQ(get_names("struct s { owned ref func(i8) -> i8 a; const ref func(i8) -> i8 b; } @external_host func e(ref func(const i8) -> const i8 f); func f(owned (ref func(i8) -> i8)[] a, ref func(i8) -> i8 b) -> ref func(i8) -> i8 { return b; } func g(ref func(ref func(i8) -> i8) f) { }"), (names{"func(i8) -> i8", "func(ref func(i8) -> i8)"}));
    //these are different types
    EXPECT_EQ(get_names("func f(ref func(ref i32) a, ref func(const ref i32) b, ref func(i32[]) c, ref func(i32[2]) d) { }"), (names{"func(ref i32)", "func(const ref i32)", "func(i32[])", "func(i32[2])"}));
}

TEST(host_value_emitter, types_that_the_host_cannot_use) {
    EXPECT_EQ(get_names("private func f(ref func(i8) a) { }"), names{});
    EXPECT_EQ(get_names("private module m { func f(ref func(i8) a) { } }"), names{});
    EXPECT_EQ(get_names("struct s { func f(ref func(i8) a) { } }"), names{});
    EXPECT_EQ(get_names("func f<T>(ref func(T) a) { }"), names{});
    EXPECT_EQ(get_names("struct box<T> { ref func(T) f; }"), names{});
    //a variable, and a lambda with its struct
    EXPECT_EQ(get_names("i32 n = 0; ref func(i8) f := (i8 x) { }; private func g() { ref func(ref func()) h := (ref func() a) { a(); n = 1; }; }"), names{});
    EXPECT_EQ(get_names("@external_c(library = \"a\") ref func f(i32 a);"), names{});
}
