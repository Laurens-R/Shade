//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/analysis/code_analyzer.hpp>
#include <compiler/frontend/ast/ast_printer.hpp>
#include <compiler/frontend/compile_context.hpp>

#include "../analysis/analyzed_source.hpp"
#include "../parser/parsed_source.hpp"

namespace {
    /// The text without the list of files, which is the same for every source.
    std::string print(const std::string_view code) {
        constexpr std::string_view files = "files:\n  0: \"\"\n\n";
        analyzed_source source(code);
        const auto text = shade::ast_printer::print(source.context);
        EXPECT_TRUE(text.starts_with(files)) << text;

        return text.substr(files.length());
    }

    /// Each part must be in the text.
    void expect_parts(const std::string_view code, const std::initializer_list<std::string_view> parts) {
        const auto text = print(code);

        for (const auto part : parts) {
            EXPECT_TRUE(text.contains(part)) << part << "\nis not in\n" << text;
        }
    }
}

TEST(ast_printer, example_of_the_design) {
    //see /docs/compiler/parser/ast.md#ast-as-text
    EXPECT_EQ(print(R"(struct point { i32 x; i32 y = 1; }

func largest(i32 a, i32 b) -> i32 {
    if (a > b) { return a; }
    return b;
}

i64 c = largest(1, 2);
)"), R"(global module
  variable 0: i64 c
  variable_definition "c": i64, module variable 0 at 0:8:5
    assignment "=" at 0:8:7
      variable_reference "c": i64, module variable 0 at 0:8:5
      conversion: i64 at 0:8:9
        function_call "largest": i32, calls largest(i32, i32) at 0:8:9
          argument 0: constant_value "1": i32 at 0:8:17
          argument 1: constant_value "2": i32 at 0:8:20

struct point
  field 0: i32 x
  field 1: i32 y
    constant_value "1": i32 at 0:1:31

function largest(i32 a, i32 b) -> i32
  conditional at 0:4:5
    argument 0: operation ">": bool at 0:4:11
      variable_reference "a": i32, parameter 0 at 0:4:9
      variable_reference "b": i32, parameter 1 at 0:4:13
    return_statement "return" at 0:4:18
      variable_reference "a": i32, parameter 0 at 0:4:25
  return_statement "return" at 0:5:5
    variable_reference "b": i32, parameter 1 at 0:5:12
)");
}

TEST(ast_printer, definitions) {
    expect_parts(R"(enum u8 color { red, green = 255 }
module io {
    private i32 count = 2;
    private func add(i32 a, i32 b = 3) -> i32 { return a + b; }
}
@external_host
func print(i32 value);
)", {
        "\nmodule io\n  variable 0: i32 count, private\n",
        "\nenum color\n  red = 0\n  green = 255\n",
        "\nfunction io::add(i32 a, i32 b) -> i32, private\n  default value of parameter 1:\n    constant_value \"3\": i32 at 0:4:37\n  return_statement \"return\" at 0:4:49\n",
        "\nfunction print(i32 value), external\n"
    });
}

TEST(ast_printer, negative_enum_value) {
    expect_parts("enum i8 level { low = -1 }", {"\nenum level\n  low = -1\n"});
}

TEST(ast_printer, generic_code) {
    expect_parts(R"(struct box<T> {
    private T value;
    constructor(T first) { value = first; }
    func get() -> T { return value; }
    func unused() { }
}
box<i32> b = box<i32>(1);
i32 c = b.get();
)", {
        "\nstruct box, template\n  field 0: T value, private\n",
        "\nstruct box<i32>\n  field 0: i32 value, private\n",
        "\nfunction box::get() -> T, template\n",
        "\nfunction box<i32>::get() -> i32\n  return_statement",
        "\nfunction box<i32>::unused(), not used\n",
        "function_call \"get\": i32, calls box<i32>::get() at 0:8:11\n        variable_reference \"b\": box<i32>, module variable 0 at 0:8:9\n"
    });
}

TEST(ast_printer, function_values) {
    expect_parts(R"(func twice(i32 a) -> i32 { return a * 2; }
func apply(ref func(i32) -> i32 f) -> i32 { return f(1); }
i32 x = 1;
apply(twice);
func test() { i32 y = 1; apply([y](i32 a) -> i32 { return a + y; }); }
)", {
        "argument 0: function_call \"twice\": ref func(i32) -> i32, function value twice(i32) at 0:4:7\n",
        "function_call: i32 at 0:2:53\n      argument 0: constant_value \"1\"",
        ", function value <lambda 5:32 of test>::<call>(i32) at 0:5:32\n",
        "\nstruct <lambda 5:32 of test>, generated\n",
        "\nfunction <lambda 5:32 of test>::<call>(i32 a) -> i32, generated\n",
        "variable_reference \"y\": i32, field "
    });
}

TEST(ast_printer, details_of_a_node) {
    expect_parts(R"(const i32 limit = -4;
i32 a = limit - 1;
i32 b = -a;
a++;
++a;
u64 size = sizeof(i32[3]);
string text = "a\n\"b" + "";
)", {
        "operation \"-\": i32, known value -5 at 0:2:15\n",
        "variable_reference \"limit\": const i32, module variable 0, constant at 0:2:9\n",
        //the left operand that does not exist is not written
        "operation \"-\": i32 at 0:3:9\n        variable_reference \"a\": i32, module variable 1 at 0:3:10\n",
        "\n  increment \"++\": i32, postfix at 0:4:2\n",
        "\n  increment \"++\": i32 at 0:5:1\n",
        "sizeof_statement \"sizeof\": u64, measures i32[3] at 0:6:12\n",
        //the value of a literal is the token after the quotation mark
        "constant_value \"a\\n\\\"b\": string at 0:7:16\n",
        "constant_value \"\": string at 0:7:27\n"
    });
}

TEST(ast_printer, errors) {
    expect_parts("i32 a = 1;\nb = 1;\nstruct point { unknown x; }\nfunc f(unknown a) { c(); }", {
        "global module, error\n  variable 0: i32 a\n",
        "\n  unknown, error\n",
        "\nstruct point, error\n  field 0: unknown x, error\n",
        "\nfunction f(unknown a), error\n"
    });
}

TEST(ast_printer, damaged_sources) {
    //something can be missing at every place in the AST after an error
    constexpr std::string_view code = R"(enum color { red, green = 5 } module io { private i32 count = 2; func add(i32 a, i32 b = 1 + 2) -> i32 { return a + b; } }
struct box<T> { T value; i32 size = 3; constructor(T first) { value = first; } func get() -> T { return value; } }
func apply(ref func(i32) -> i32 f) -> i32 { return f(1); } const i32 limit = 4;
func main() { owned ref box<i32> b := new box<i32>(1); i32 x = -b.get() + limit; x++; if (x > 1) { x = 2; } else { ; }
for (i32 i = 0; i < 3; i++) { continue; } i32[3] items = { 1, 2, 3 }; foreach (i32 item in items) { x += item; } while (true) { break; }
color c = color::green; apply([x](i32 v) -> i32 { return v + x; }); u64 s = sizeof(i32); x = x > 1 ? io::add(1) : i32(c); exit x; })";
    const analyzed_source undamaged(code);
    ASSERT_EQ(undamaged.describe_errors(), "");

    for (size_t index = 0; index < undamaged.tokens.size(); ++index) {
        parsed_source source([&undamaged, index](shade::compile_context &) {
            auto tokens = undamaged.tokens;
            tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(index));

            return tokens;
        });
        shade::code_analyzer(source.context).analyze();
        EXPECT_TRUE(shade::ast_printer::print(source.context).starts_with("files:\n")) << index;
    }
}
