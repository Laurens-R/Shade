//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/c_type.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/platform.hpp>

#include "emitted_source.hpp"

using shade::c_type;
using shade::external_function_kind;

TEST(external_functions_emitter, host_function) {
    const emitted_source source("module game {\n@external_host\nfunc draw(const i32 x, u8 color) -> bool;\n}");
    ASSERT_EQ(source.program.external_functions.size(), 1);
    const auto &function = source.program.external_functions[0];

    EXPECT_EQ(function.kind, external_function_kind::host);
    EXPECT_EQ(function.declaration, (shade::function_declaration{.path = "game::draw", .parameter_types = {"i32", "u8"}, .return_type = "bool"}));
    EXPECT_EQ(function.signature.parameters, (std::vector{shade::bytecode_type::i32, shade::bytecode_type::i8}));
    EXPECT_TRUE(function.libraries.empty());
}

TEST(external_functions_emitter, c_function) {
    const emitted_source source(R"(
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows", name = "_print")
@external_c(library = "c")
ref func print(u16 a, f32 b, ...) -> i32;
)");
    ASSERT_EQ(source.program.external_functions.size(), 1);
    const auto &function = source.program.external_functions[0];

    EXPECT_EQ(function.kind, external_function_kind::c_library);
    EXPECT_EQ(function.c_signature, (shade::c_signature{.parameters = {c_type::u16, c_type::f32}, .result = c_type::i32, .has_variable_arguments = true}));
    EXPECT_EQ(function.libraries, (std::vector<shade::external_library>{
        {.only_for = shade::platform::macos, .library = "libc", .name = "print"},
        {.only_for = shade::platform::windows, .library = "ucrtbase", .name = "_print"},
        {.library = "c", .name = "print"}
    }));
}

TEST(external_functions_emitter, functions_for_the_host) {
    const emitted_source source(R"(
module game {
    func update(f64 time, const i32 count) -> bool { return true; }
    private func hidden() { }
}
private module secret {
    func also_hidden() { }
}
func main() { }
)");
    std::vector<std::string> functions;

    for (const auto &callable : source.program.callable_functions) {
        functions.push_back(callable.declaration.get_text() + " -> " + callable.declaration.return_type);
        EXPECT_EQ(source.program.functions[shade::get_index(callable.function)].name, callable.declaration.path);
    }

    EXPECT_EQ(functions, (std::vector<std::string>{"game::update(f64, i32) -> bool", "main() -> "}));
}

TEST(external_functions_emitter, call_with_variable_arguments) {
    expect_code("@external_c(library = \"a\") ref func call(i8 a, ...) -> i32;\nfunc test(i8 a, f32 b) { call(a, a, b, 5, true); }", "test", R"(  block 0 (%0: i8, %1: f32):
    %2 = slot_address 0
    store i8 %2, 0, %0
    %3 = slot_address 1
    store f32 %3, 0, %1
    %4 = slot_address 0
    %5 = load i8 %4, 0
    %6 = slot_address 0
    %7 = load i8 %6, 0
    %8 = extend_signed i32 %7
    %9 = slot_address 1
    %10 = load f32 %9, 0
    %11 = float_extend f64 %10
    %12 = constant i64 5
    %13 = constant bool true
    %14 = extend_unsigned i32 %13
    %15 = call_external 0, %5, %8, %11, %12, %14 at 0:2
    return
)");
}

TEST(external_functions_emitter, call_to_the_host) {
    expect_code("@external_host func add(i64 a, i64 b) -> i64;\nfunc test() -> i64 { return add(1, 2); }", "test", R"(  block 0:
    %0 = constant i64 1
    %1 = constant i64 2
    %2 = call_external 0, %0, %1 at 0:2
    return %2
)");
}

TEST(external_functions_emitter, structs_and_addresses_for_c) {
    const emitted_source source(R"(
struct pair { f32 a; f32 b; }
struct line { pair from; pair[2] others; }
struct mixed { f32 a; i32 b; }
struct wide { f32 a; f64 b; }
struct empty { }
struct addresses { ptr i32 a; }
@external_c(library = "a")
ref func call(line a, mixed b, wide c, empty d, addresses e, ref line f, ptr line g, line[2] h) -> line;
)");
    ASSERT_EQ(source.program.external_functions.size(), 1);
    const auto &function = source.program.external_functions[0];
    const shade::c_struct line{.size = 24, .alignment = 4, .floating_point_type = c_type::f32};

    EXPECT_EQ(function.c_signature, (shade::c_signature{.parameters = {line, shade::c_struct{.size = 8, .alignment = 4}, shade::c_struct{.size = 16, .alignment = 8}, shade::c_struct{.size = 0, .alignment = 1}, shade::c_struct{.size = 8, .alignment = 8}, c_type::address, c_type::address, c_type::address}, .result = line}));
    EXPECT_EQ(function.signature.parameters, std::vector(9, shade::bytecode_type::address));
    EXPECT_TRUE(function.signature.results.empty());
}

TEST(external_functions_emitter, call_with_addresses) {
    const emitted_source source("struct s { i64 a; } @external_c(library = \"a\") ref func call(ref i32 r, i32[2] a, ...) -> ref i32;\nfunc test(i32[2] a, s b, ptr s c) { call(a[0], a, b, c, null, a) = 5; }");
    //C gets the address of the array itself, and that of a copy of the struct
    EXPECT_EQ(source.describe_code("test"), R"(  block 0 (%0: address, %1: address, %2: address):
    %3 = slot_address 0
    store address %3, 0, %2
    %4 = constant i64 0
    %5 = constant i64 2
    check_bounds %4, %5 at 0:2
    %6 = element_address %0, %4, 4
    %7 = constant i64 4
    %8 = slot_address 1
    %9 = constant i64 8
    copy_memory %8, %1, %9
    %10 = slot_address 0
    %11 = load address %10, 0
    %12 = constant address 0
    %13 = call_external 0, %6, %0, %8, %11, %12, %0 at 0:2
    %14 = constant i64 4
    check_null %13 at 0:2
    %15 = constant i32 5
    store i32 %13, 0, %15
    return
)");
    EXPECT_EQ(source.program.functions[0].variable_argument_types, (std::vector<shade::c_value_type>{shade::c_struct{.size = 8, .alignment = 8}, c_type::address, c_type::address, c_type::address}));
}
