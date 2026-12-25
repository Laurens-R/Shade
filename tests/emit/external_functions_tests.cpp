//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <string_view>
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

TEST(external_functions, constant_copies_in_a_function_type) {
    const emitted_source source(R"(
struct s { const ref func(const i32) a; ref func(const ref i32, const ref func(const string)) b; }
@external_host
func draw(const ref func(const s, const i32[2]) f, const ref func(const i32)[] g) -> ref func(const u8) -> ref func(const char);
)");

    //the caller does not notice whether the function can change its own copy, but everything else counts
    EXPECT_EQ(source.program.external_functions[0].declaration.get_text(), "draw(ref func(s, i32[2]), const ref func(i32)[])");
    EXPECT_EQ(source.program.external_functions[0].declaration.return_type, "ref func(u8) -> ref func(char)");
    EXPECT_EQ(source.program.structs[0].fields[0].type, "const ref func(i32)");
    EXPECT_EQ(source.program.structs[0].fields[1].type, "ref func(const ref i32, ref func(string))");
}

TEST(external_functions, constant_copies_as_a_result) {
    const emitted_source source(R"(
struct s { ref func() -> const i32 a; const i32 b; ref func() -> const ref func(const i32) -> const s c; }
@external_host
func number() -> const i32;
@external_host
func handler() -> const ref func() -> const string;
@external_host
func array() -> const i32[2];
@external_host
func value() -> const s;
@external_host
func reference() -> const ref s;
@external_host
func borrowed() -> const i32[];
@external_host
func address() -> const ptr i32;
@external_host
func addresses() -> const ref s[2];
func own() -> const char { return 'a'; }
)");
    std::vector<std::string> types;

    for (const auto &external : source.program.external_functions) {
        if (external.kind == external_function_kind::host) {
            types.push_back(external.declaration.return_type);
        }
    }

    //everything that says something about what the result refers to counts
    EXPECT_EQ(types, (std::vector<std::string>{"i32", "ref func() -> string", "i32[2]", "s", "const ref s", "const i32[]", "const ptr i32", "const ref s[2]"}));
    EXPECT_EQ(source.program.callable_functions.back().declaration.return_type, "char");
    EXPECT_EQ(source.program.structs[0].fields[0].type, "ref func() -> i32");
    EXPECT_EQ(source.program.structs[0].fields[1].type, "const i32");
    EXPECT_EQ(source.program.structs[0].fields[2].type, "ref func() -> ref func(i32) -> s");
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

TEST(external_functions_emitter, strings_for_c) {
    const emitted_source source("struct person { string name; i32 id; } struct floats { f64 a; string b; } @external_c(library = \"a\") ref func call(string a, ref string b, person c, floats d, ...) -> person;");
    ASSERT_EQ(source.program.external_functions.size(), 1);
    const shade::c_struct person{.size = 24, .alignment = 8};
    EXPECT_EQ(source.program.external_functions[0].c_signature, (shade::c_signature{.parameters = {c_type::address, c_type::address, person, person}, .result = person, .has_variable_arguments = true}));
    EXPECT_EQ(source.program.external_functions[0].signature.parameters, std::vector(5, shade::bytecode_type::address));
}

TEST(external_functions_emitter, strings_for_the_host) {
    const emitted_source source("struct person { string name; } @external_host func f(const string a, const ref string b, person c) -> string;");
    ASSERT_EQ(source.program.external_functions.size(), 1);
    const auto &function = source.program.external_functions[0];
    EXPECT_EQ(function.declaration, (shade::function_declaration{.path = "f", .parameter_types = {"string", "const ref string", "person"}, .return_type = "string"}));
    EXPECT_EQ(function.signature.parameters, (std::vector{shade::bytecode_type::address, shade::bytecode_type::i64, shade::bytecode_type::address, shade::bytecode_type::i64, shade::bytecode_type::address}));
    EXPECT_EQ(function.signature.results, (std::vector{shade::bytecode_type::address, shade::bytecode_type::i64}));
}

namespace {
    constexpr std::string_view string_functions = "struct person { string name; } string other; func make() -> string { return other; } @external_c(library = \"a\") ref func compare(string a, string b) -> i32; @external_c(library = \"a\") ref func use(person p, ...) -> person;\n";
}

TEST(external_functions_emitter, string_that_c_only_reads) {
    //nothing is counted
    expect_code(std::string(string_functions) + "func test(ref string a) { compare(a, \"x\"); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    %7 = data_address 0
    %8 = constant i64 1
    %9 = call_external 0, %5, %7 at 0:2
    return
)");
}

TEST(external_functions_emitter, string_that_a_later_argument_can_replace) {
    //the statement shares the text and releases it again
    expect_code(std::string(string_functions) + "func test(ref string a) { compare(a, make()); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 3, %5 at 0:2
    %7 = slot_address 1
    store address %7, 0, %5
    %8, %9 = call 0 at 0:2
    %10 = slot_address 2
    store address %10, 0, %8
    %11 = call_external 0, %5, %8 at 0:2
    %12 = slot_address 2
    %13 = load address %12, 0
    call 4, %13 at 0:2
    %14 = slot_address 1
    %15 = load address %14, 0
    call 4, %15 at 0:2
    return
)");
}

TEST(external_functions_emitter, struct_with_a_string_for_c) {
    //C gets a copy that is not counted, and the texts of the result are shared
    expect_code(std::string(string_functions) + "func test(ref person a) { use(a); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:2
    %6 = slot_address 2
    %7 = constant i64 16
    copy_memory %6, %5, %7
    call_external 1, %3, %6 at 0:2
    call 4, %3 at 0:2
    %8 = slot_address 1
    %9 = function_address 5
    %10 = constant i64 1
    call 6, %8, %9, %10 at 0:2
    return
)");
}

TEST(external_functions_emitter, address_of_an_array) {
    expect_code("func test(i32[2] a, i32[] b) { ptr i32 p := ptr(a); p := ptr(b); }", "test", R"(  block 0 (%0: address, %1: address, %2: i64):
    %3 = slot_address 0
    store address %3, 0, %1
    store i64 %3, 8, %2
    %4 = slot_address 1
    %5 = constant i64 2
    store address %4, 0, %0
    %6 = slot_address 1
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = load i64 %7, 8
    store address %6, 0, %8
    return
)");
}
