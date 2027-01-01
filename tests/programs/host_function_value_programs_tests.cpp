//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/function.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_function.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "compiled_source.hpp"

using shade::array;
using shade::function;
using shade::owned_array;
using shade::owned_function;
using shade::owned_reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

//function values that the host receives, keeps, calls and gives back. See /docs/runtime/external-functions.md#types-of-part-6.
namespace {
    using number_function = int32_t(int32_t);
    using text_function = runtime_string(runtime_string);

    struct point {
        int32_t x;
        int32_t y;
    };

    struct handlers {
        function<number_function> first;
        owned_function<text_function> second;
        std::array<function<number_function>, 2> others;
    };

    struct pair_of_functions {
        function<number_function> first;
        function<number_function> second;
    };

    struct large {
        std::array<int64_t, 5> values;
    };

    /// What the host keeps between two calls. Each test starts and ends without a value.
    owned_function<number_function> kept;
    owned_function<text_function> kept_text;
    function<number_function> remembered;

    int32_t apply(const function<number_function> call, const int32_t number) {
        return call(number);
    }

    int32_t apply_owned(const owned_function<number_function> call, const int32_t number) {
        return call(number) + call.borrow()(number);
    }

    runtime_string apply_text(const function<text_function> call, runtime_string text) {
        return call(std::move(text));
    }

    void keep(owned_function<number_function> call) {
        kept = std::move(call);
    }

    void keep_text(owned_function<text_function> call) {
        kept_text = std::move(call);
    }

    int32_t call_kept(const int32_t number) {
        return kept ? kept(number) : -1;
    }

    runtime_string call_kept_text(runtime_string text) {
        return kept_text(std::move(text));
    }

    owned_function<number_function> take_kept() {
        return std::move(kept);
    }

    void release_kept() {
        kept.reset();
        kept_text.reset();
    }

    void remember(const function<number_function> call) {
        remembered = call;
    }

    int32_t call_remembered(const int32_t number) {
        return remembered(number);
    }

    function<number_function> get_remembered() {
        return remembered;
    }

    function<number_function> pass(const function<number_function> call) {
        return call;
    }

    owned_function<number_function> pass_owned(owned_function<number_function> call) {
        auto moved = std::move(call);
        return moved;
    }

    void ignore(owned_function<text_function>, owned_function<number_function>) {
    }

    int32_t apply_all(const array<const function<number_function>> functions, const int32_t number) {
        int32_t result = 0;

        for (const auto &call : functions) {
            result = result * 10 + (call ? call(number) : 0);
        }

        return result;
    }

    std::array<function<number_function>, 2> turn(const std::array<function<number_function>, 2> functions) {
        return {functions[1], functions[0]};
    }

    pair_of_functions turn_pair(const pair_of_functions functions) {
        return {.first = functions.second, .second = functions.first};
    }

    value<std::array<owned_function<text_function>, 2>> turn_owned(value<std::array<owned_function<text_function>, 2>> functions) {
        std::swap((*functions)[0], (*functions)[1]);
        return functions;
    }

    owned_array<owned_function<text_function>> drop_first(owned_array<owned_function<text_function>> functions) {
        functions[0] = nullptr;
        return functions;
    }

    value<handlers> change(runtime &owner, value<handlers> object) {
        auto result = owner.create_value<handlers>();
        result->first = object->others[0];
        result->others[1] = object->first;
        //the lambda that `object` has afterwards is null
        result->second = std::move(object->second);

        return result;
    }

    owned_reference<point> map(const function<owned_reference<point>(owned_reference<point>)> call, owned_reference<point> object) {
        return call(std::move(object));
    }

    point map_point(const function<point(point)> call, const point value) {
        return call(call({value.x + 1, value.y}));
    }

    int32_t call_in_call(const function<int32_t(function<number_function>)> outer, const function<number_function> inner) {
        return outer(inner);
    }

    template <size_t>
    using number_for = int64_t;

    template <typename indexes>
    struct many_parameters;

    /// Calls a function with this many parameters.
    template <size_t... indexes>
    struct many_parameters<std::index_sequence<indexes...>> {
        static large call(const function<large(number_for<indexes>...)> call) {
            return call(static_cast<int64_t>(indexes + 1)...);
        }
    };

    int32_t twice(const int32_t number) {
        if (number == 13) {
            throw std::invalid_argument("The host does not want 13.");
        }

        return number * 2;
    }

    /// The program has ended afterwards, although the exception stops here.
    int32_t catch_error(const function<number_function> call) {
        try {
            return call(0);
        } catch (const std::exception &) {
            return 5;
        }
    }

    constexpr std::string_view declarations = R"(struct point { i32 x; i32 y; } struct large { i64[5] values; }
@preserve struct handlers { ref func(i32) -> i32 first; owned ref func(string) -> string second; (ref func(i32) -> i32)[2] others; }
struct pair_of_functions { ref func(i32) -> i32 first; ref func(i32) -> i32 second; }
@external_host func apply(ref func(i32) -> i32 call, i32 number) -> i32;
@external_host func apply_owned(owned ref func(i32) -> i32 call, i32 number) -> i32;
@external_host func apply_text(ref func(string) -> string call, string s) -> string;
@external_host func keep(owned ref func(i32) -> i32 call);
@external_host func keep_text(owned ref func(string) -> string call);
@external_host func call_kept(i32 number) -> i32;
@external_host func call_kept_text(string s) -> string;
@external_host func take_kept() -> owned ref func(i32) -> i32;
@external_host func release_kept();
@external_host func remember(ref func(i32) -> i32 call);
@external_host func call_remembered(i32 number) -> i32;
@external_host func get_remembered() -> ref func(i32) -> i32;
@external_host func pass(const ref func(i32) -> i32 call) -> ref func(i32) -> i32;
@external_host func pass_owned(owned ref func(i32) -> i32 call) -> owned ref func(i32) -> i32;
@external_host func ignore(owned ref func(string) -> string a, owned ref func(i32) -> i32 b);
@external_host func apply_all((const ref func(i32) -> i32)[] functions, i32 number) -> i32;
@external_host func turn((ref func(i32) -> i32)[2] functions) -> (ref func(i32) -> i32)[2];
@external_host func turn_pair(pair_of_functions functions) -> pair_of_functions;
@external_host func turn_owned((owned ref func(string) -> string)[2] functions) -> (owned ref func(string) -> string)[2];
@external_host func drop_first((owned ref func(string) -> string)[] functions) -> (owned ref func(string) -> string)[];
@external_host func change(handlers object) -> handlers;
@external_host func map(ref func(owned ref point) -> owned ref point call, owned ref point object) -> owned ref point;
@external_host func map_point(ref func(point) -> point call, point value) -> point;
@external_host func call_in_call(ref func(ref func(i32) -> i32) -> i32 outer, ref func(i32) -> i32 inner) -> i32;
@external_host func twice(i32 number) -> i32;
@external_host func catch_error(ref func(i32) -> i32 call) -> i32;
@external_c(library = "libc", platform = "macos") @external_c(library = "ucrtbase", platform = "windows") ref func abs(i32 value) -> i32;
@external_c(library = "shade_test_library") ref func missing(i32 value) -> i32;
func triple(i32 x) -> i32 { return x * 3; }
func text(i32 x) -> string { return "text " + string(x); }
func adder(i32 n) -> owned ref func(i32) -> i32 { return [n](i32 x) -> i32 { return x + n; }; }
func joiner(i32 n) -> owned ref func(string) -> string { string s = text(n); return [s](string t) -> string { return s + t; }; }
)";

    /// The line of the first code after the declarations.
    constexpr auto first_line = 1 + std::ranges::count(declarations, '\n');

    template <size_t count>
    void add_many_parameters(runtime &runtime) {
        runtime.add_optional_function<&many_parameters<std::make_index_sequence<count>>::call>("call_many");
    }

    /// Describes how the program ended, and whether blocks are left if it finished.
    std::string describe_run(const std::string_view code, const bool is_debug_build, const bool is_kept) {
        runtime runtime;
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_struct<large>("large").field<&large::values>("values");
        runtime.add_struct<handlers>("handlers").field<&handlers::first>("first").field<&handlers::second>("second").field<&handlers::others>("others");
        runtime.add_struct<pair_of_functions>("pair_of_functions").field<&pair_of_functions::first>("first").field<&pair_of_functions::second>("second");
        runtime.add_function<&apply>("apply");
        runtime.add_function<&apply_owned>("apply_owned");
        runtime.add_function<&apply_text>("apply_text");
        runtime.add_function<&keep>("keep");
        runtime.add_function<&keep_text>("keep_text");
        runtime.add_function<&call_kept>("call_kept");
        runtime.add_function<&call_kept_text>("call_kept_text");
        runtime.add_function<&take_kept>("take_kept");
        runtime.add_function<&release_kept>("release_kept");
        runtime.add_function<&remember>("remember");
        runtime.add_function<&call_remembered>("call_remembered");
        runtime.add_function<&get_remembered>("get_remembered");
        runtime.add_function<&pass>("pass");
        runtime.add_function<&pass_owned>("pass_owned");
        runtime.add_function<&ignore>("ignore");
        runtime.add_function<&apply_all>("apply_all");
        runtime.add_function<&turn>("turn");
        runtime.add_function<&turn_pair>("turn_pair");
        runtime.add_function<&turn_owned>("turn_owned");
        runtime.add_function<&drop_first>("drop_first");
        runtime.add_function<&change>("change");
        runtime.add_function<&map>("map");
        runtime.add_function<&map_point>("map_point");
        runtime.add_function<&call_in_call>("call_in_call");
        runtime.add_function<&twice>("twice");
        runtime.add_function<&catch_error>("catch_error");
        add_many_parameters<31>(runtime);
        add_many_parameters<32>(runtime);
        add_many_parameters<40>(runtime);
        runtime.add_library_folder(SHADE_TEST_LIBRARY_FOLDER);

        if (const auto loaded = runtime.load(compile_source(std::string(declarations) + std::string(code), is_debug_build)); !loaded) {
            return "load error: " + loaded.error().front().text;
        }

        const auto result = runtime.run();
        remembered = nullptr;

        //after `exit` or an error, or after the end, this does nothing
        if (!is_kept) {
            release_kept();
        }

        const auto ended = runtime.end();
        release_kept();

        if (!result) {
            return result.error().what();
        }

        if (*result != 0) {
            return "exit code " + std::to_string(*result);
        }

        return ended ? "blocks " + std::to_string(runtime.get_memory_usage().block_count) : ended.error().what();
    }

    void expect_end(const std::string_view code, const std::string_view description, const bool is_kept = false) {
        SCOPED_TRACE(code);
        EXPECT_EQ(describe_run(code, true, is_kept), description) << "in a debug build";
        EXPECT_EQ(describe_run(code, false, is_kept), description) << "in a release build";
    }

    /// Runs the statements in a function `test`, which returns a number that must be 0. No block may be left.
    void expect_finished(const std::string_view statements) {
        expect_end("\nfunc test() -> i32 {\n" + std::string(statements) + "\n}\nfunc main() { i32 result = test(); if (result != 0) { exit result; } }", "blocks 0");
    }

    /// The first line of the code is 0.
    void expect_error(const std::string_view code, const int32_t line, const std::string_view text) {
        expect_end(code, "main.shade:" + std::to_string(first_line + line) + ": " + std::string(text));
    }
}

TEST(host_function_value_programs, each_kind_of_function) {
    expect_finished("return apply(triple, 5) == 15 ? 0 : 1;");
    expect_finished("return apply((i32 x) -> i32 { return x + 1; }, 5) == 6 ? 0 : 1;");
    expect_finished("i32 n = 10; i32 result = apply((i32 x) -> i32 { n += x; return n; }, 5); return result == 15 && n == 15 ? 0 : 1;");
    expect_finished("string s = text(5); string t = apply_text([s](string a) -> string { return s + a; }, \"!\"); return t == \"text 5!\" ? 0 : 1;");
    expect_finished("string s = text(5); string t = apply_text((string a) -> string { return a + s; }, text(6)); return t == \"text 6text 5\" ? 0 : 1;");
    expect_finished("return apply(abs, -5) == 5 && apply(twice, 5) == 10 ? 0 : 1;");
}

TEST(host_function_value_programs, function_with_an_owner) {
    expect_finished("return apply_owned(adder(3), 5) == 16 ? 0 : 1;");
    expect_finished("owned ref func(i32) -> i32 f <- adder(3); i32 a = apply(f, 1); return a == 4 && apply_owned(<- f, 2) == 10 ? 0 : 1;");
    expect_finished("ignore(joiner(1), adder(2)); ignore(null, null); ignore([](string s) -> string { return s; }, null); return 0;");
    expect_finished("owned ref func(string) -> string f <- joiner(1); return apply_text(f, \"!\") == \"text 1!\" ? 0 : 1;");
}

TEST(host_function_value_programs, null) {
    expect_finished("return pass(null) :== null ? 0 : 1;");
    expect_finished("return pass_owned(null) :== null ? 0 : 1;");
    expect_finished("keep(null); return call_kept(1) == -1 && take_kept() :== null ? 0 : 1;");
    expect_error("\napply(null, 1);\nexit 1;", 1, "A value that is null is used.");
    expect_error("\n\napply_owned(null, 1);\nexit 1;", 2, "A value that is null is used.");
}

TEST(host_function_value_programs, same_value_after_the_host) {
    expect_finished("return pass(triple) :== triple && pass(triple) !== null ? 0 : 1;");
    expect_finished("return pass(abs) :== abs && pass(twice) :== twice && pass(abs) !== twice ? 0 : 1;");
    expect_finished("i32 n = 1; ref func(i32) -> i32 f := (i32 x) -> i32 { return x + n; }; ref func(i32) -> i32 g := (i32 x) -> i32 { return x + n; }; return pass(f) :== f && pass(f) !== g && pass(f)(1) == 2 ? 0 : 1;");
    expect_finished("owned ref func(i32) -> i32 f <- adder(1); ref func(i32) -> i32 g := f; f <- pass_owned(<- f); return f :== g && f(1) == 2 ? 0 : 1;");
    expect_finished("remember(triple); return get_remembered() :== triple ? 0 : 1;");
}

TEST(host_function_value_programs, host_keeps_a_function) {
    //the host calls it from another host function
    expect_finished("remember(triple); i32 a = call_remembered(2); remember(twice); return a == 6 && call_remembered(2) == 4 ? 0 : 1;");
    expect_finished("i32 n = 5; ref func(i32) -> i32 f := (i32 x) -> i32 { return x + n; }; remember(f); n = 7; return call_remembered(1) == 8 ? 0 : 1;");
    expect_finished("keep(adder(3)); i32 a = call_kept(1); keep_text(joiner(4)); return a == 4 && call_kept(2) == 5 && call_kept_text(\"!\") == \"text 4!\" ? 0 : 1;");
    //the lambda keeps its own copies
    expect_finished("i32 n = 0; keep([n](i32 x) -> i32 { n += x; return n; }); call_kept(2); return call_kept(3) == 5 && n == 0 ? 0 : 1;");
    //a function that is called can give the host another one
    expect_finished("keep(adder(1)); remember((i32 x) -> i32 { keep(adder(x)); return call_kept(100); }); return call_remembered(20) == 120 && call_kept(1) == 21 ? 0 : 1;");
}

TEST(host_function_value_programs, release_by_the_host) {
    //assigned over, moved, given back, and released before the end
    expect_finished("keep(adder(1)); keep(adder(2)); keep_text(joiner(1)); keep_text(joiner(2)); return call_kept_text(\"\") == \"text 2\" ? 0 : 1;");
    expect_finished("keep(adder(1)); { owned ref func(i32) -> i32 f <- take_kept(); if (f(1) != 2 || call_kept(1) != -1) { return 1; } } return 0;");
    expect_finished("keep(adder(1)); keep_text(joiner(1)); release_kept(); return call_kept(1) == -1 ? 0 : 1;");
    expect_finished("take_kept(); keep(adder(1)); take_kept(); return 0;");
}

TEST(host_function_value_programs, value_that_the_host_has_at_the_end) {
    //the lambda, and the lambda with its text
    expect_end("keep(adder(1)); keep_text(joiner(1));", "blocks 3", true);
    expect_end("keep(adder(1)); keep_text(joiner(1)); exit 5;", "exit code 5", true);
    expect_end("keep(adder(1)); keep_text(joiner(1)); exit 5;", "exit code 5");
    expect_error("keep(adder(1)); keep_text(joiner(1));\ni32 a = 0; a = 1 / a;", 1, "An integer is divided by zero.");
}

TEST(host_function_value_programs, arrays) {
    expect_finished("(ref func(i32) -> i32)[3] items = { triple, null, twice }; return apply_all(items, 1) == 302 && apply_all({ triple, twice }, 2) == 64 ? 0 : 1;");
    expect_finished("(ref func(i32) -> i32)[2] items = turn({ triple, abs }); return items[0] :== abs && items[1](2) == 6 ? 0 : 1;");
    expect_finished("(owned ref func(string) -> string)[2] items = turn_owned({ joiner(1), joiner(2) }); return items[0](\"\") == \"text 2\" && items[1](\"\") == \"text 1\" ? 0 : 1;");
    expect_finished("(owned ref func(string) -> string)[] items <- drop_first({ joiner(1), joiner(2) }); return items[0] :== null && items[1](\"\") == \"text 2\" ? 0 : 1;");
}

TEST(host_function_value_programs, fields) {
    expect_finished("handlers h = change({ first := triple, second <- joiner(1), others = { twice, null } }); return h.first :== twice && h.others[0] :== null && h.others[1] :== triple && h.second(\"!\") == \"text 1!\" ? 0 : 1;");
    expect_finished("change({ first := null, second := null, others = { null, null } }); return 0;");
    expect_finished("pair_of_functions p = turn_pair({ first := triple, second := abs }); return p.first(-1) == 1 && p.second(1) == 3 ? 0 : 1;");
}

TEST(host_function_value_programs, owned_types_and_structs) {
    expect_finished("i32 n = 5; owned ref point p <- map((owned ref point q) -> owned ref point { q.x += n; return q; }, new point{ x = 1, y = 2 }); return p.x == 6 && p.y == 2 ? 0 : 1;");
    expect_finished("owned ref point p <- map((owned ref point q) -> owned ref point { return null; }, new point{ x = 1, y = 2 }); return p :== null ? 0 : 1;");
    expect_finished("i32 n = 5; point p = map_point((point q) -> point { return { x = q.y + n, y = q.x }; }, { x = 1, y = 2 }); return p.x == 7 && p.y == 7 ? 0 : p.x * 10 + p.y;");
}

TEST(host_function_value_programs, function_that_receives_a_function) {
    expect_finished("i32 n = 2; return call_in_call((ref func(i32) -> i32 f) -> i32 { return f(n) + apply(f, 10); }, triple) == 36 ? 0 : 1;");
    expect_finished("i32 n = 2; return apply((i32 x) -> i32 { return apply((i32 y) -> i32 { return apply(triple, y) + n; }, x) + n; }, 1) == 7 ? 0 : 1;");
}

TEST(host_function_value_programs, many_parameters) {
    for (const size_t count : {31, 32, 40}) {
        SCOPED_TRACE(count);
        std::string types;
        std::string parameters;
        std::string sum = "0";
        size_t expected = 0;

        for (size_t index = 1; index <= count; ++index) {
            const auto name = "a" + std::to_string(index);
            types += index == 1 ? "i64" : ", i64";
            parameters += (index == 1 ? "i64 " : ", i64 ") + name;
            sum += " + " + name + " * " + std::to_string(index);
            expected += index * index;
        }

        const std::string body = "{ return { values = { n + " + sum + ", a1, a" + std::to_string(count) + ", n, 5 } }; }";
        const std::string check = "if (r.values[0] != n + " + std::to_string(expected) + " || r.values[1] != 1 || r.values[2] != " + std::to_string(count) + " || r.values[3] != n || r.values[4] != 5) { exit 1; }\n";
        expect_end("@external_host func call_many(ref func(" + types + ") -> large f) -> large;\n"
            "func ordinary(" + parameters + ") -> large { i64 n = 0; " + body.substr(1) + "\n"
            "{ i64 n = 0; large r = call_many(ordinary); " + check + " }\n"
            "{ i64 n = 1000; large r = call_many((" + parameters + ") -> large " + body + "); " + check + " }\n", "blocks 0");
    }
}

TEST(host_function_value_programs, errors_through_several_levels) {
    const std::string_view division = "An integer is divided by zero.";
    expect_error("i32 zero = 0;\napply((i32 x) -> i32 {\nreturn x / zero; }, 1);\nexit 1;", 2, division);
    expect_error("i32 zero = 0;\nkeep([zero](i32 x) -> i32 {\nreturn x / zero; });\nkeep_text(joiner(1));\ncall_kept(1);\nexit 1;", 2, division);
    expect_error("i32 zero = 0;\napply((i32 x) -> i32 {\nreturn apply((i32 y) -> i32 {\nreturn y / zero; }, x); }, 1);\nexit 1;", 3, division);
    expect_end("apply((i32 x) -> i32 { exit 7; }, 1); exit 1;", "exit code 7");
    expect_end("apply((i32 x) -> i32 { return apply((i32 y) -> i32 { exit 7; }, x); }, 1); exit 1;", "exit code 7");
    //the host stops the exception, but the program has ended
    expect_error("i32 zero = 0;\ncatch_error((i32 x) -> i32 { return x / zero; });\nexit 1;", 1, division);
    expect_end("catch_error((i32 x) -> i32 { exit 7; }); exit 1;", "exit code 7");
}

TEST(host_function_value_programs, errors_of_a_function_of_the_host_or_of_c) {
    //the lambda has a line, but a call by the host itself has none
    expect_error("apply((i32 x) -> i32 {\nreturn twice(x); }, 13);\nexit 1;", 1, "The host does not want 13.");
    expect_end("apply(twice, 13);\nexit 1;", "The host does not want 13.");
    expect_end("remember(twice); call_remembered(13); exit 1;", "The host does not want 13.");
    expect_end("apply(missing, 1);\nexit 1;", "The library `shade_test_library` has no function `missing`.");
}
