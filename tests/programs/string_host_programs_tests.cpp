//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "compiled_source.hpp"

using shade::array;
using shade::owned_array;
using shade::reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

//programs that exchange strings with functions of the host. See /docs/language/functions.md#exchanging-values-with-the-host.
namespace {
    struct person {
        runtime_string name;
        int32_t id;
    };

    /// What the host keeps between two calls. Each test starts and ends with null.
    runtime_string kept;

    void keep(runtime_string text) {
        kept = std::move(text);
    }

    runtime_string get_kept() {
        return kept;
    }

    runtime_string create(runtime &owner, const int32_t number) {
        return owner.create_string("text " + std::to_string(number));
    }

    int64_t get_size(const runtime_string text) {
        return text ? static_cast<int64_t>(text.length()) : -1;
    }

    /// Both are the same if Shade passes them in the right order.
    bool are_equal(const int8_t, const runtime_string first, const double, const runtime_string second) {
        return first.get_text() == second.get_text();
    }

    runtime_string give_back(runtime_string text) {
        return text;
    }

    owned_array<runtime_string> read_lines(runtime &owner, const reference<const runtime_string> path) {
        return owner.create_array<runtime_string>({*path, owner.create_string(std::string(path->get_text()) + "!"), nullptr});
    }

    void replace_all(const array<runtime_string> texts, const reference<runtime_string> last) {
        for (auto &text : texts) {
            text = *last;
        }

        *last = nullptr;
    }

    value<person> change(runtime &owner, value<person> object, const value<std::array<runtime_string, 2>> names) {
        object->name = owner.create_string(std::string((*names)[1].get_text()) + std::string(object->name.get_text()));

        return object;
    }

    value<std::array<runtime_string, 2>> swap(value<std::array<runtime_string, 2>> names) {
        std::swap((*names)[0], (*names)[1]);

        return names;
    }

    void fail(const runtime_string text) {
        throw std::invalid_argument("The host does not want " + std::string(text.get_text()) + ".");
    }

    /// Calls the program again while the host has strings.
    runtime_string call_program(runtime &owner, const runtime_string path, const runtime_string argument) {
        const auto own = owner.create_string("own");

        return (*owner.find_function<runtime_string(runtime_string, runtime_string)>(path.get_text()))(argument, own);
    }

    constexpr std::string_view declarations = R"(
struct person { string name; i32 id; }
@external_host
func keep(string text);
@external_host
func get_kept() -> string;
@external_host
func create(i32 number) -> string;
@external_host
func get_size(string text) -> i64;
@external_host
func are_equal(i8 a, string first, f64 b, string second) -> bool;
@external_host
func give_back(string text) -> string;
@external_host
func read_lines(const ref string path) -> owned string[];
@external_host
func replace_all(string[] texts, ref string last);
@external_host
func change(person p, string[2] names) -> person;
@external_host
func swap(string[2] names) -> string[2];
@external_host
func fail(string text);
@external_host
func call_program(string path, string argument) -> string;
i32 count;
func check(bool b) { count = b ? count + 1 : -1000; }
)";

    void add_functions(runtime &runtime) {
        runtime.add_struct<person>("person").field<&person::name>("name").field<&person::id>("id");
        runtime.add_function<&keep>("keep");
        runtime.add_function<&get_kept>("get_kept");
        runtime.add_function<&create>("create");
        runtime.add_function<&get_size>("get_size");
        runtime.add_function<&are_equal>("are_equal");
        runtime.add_function<&give_back>("give_back");
        runtime.add_function<&read_lines>("read_lines");
        runtime.add_function<&replace_all>("replace_all");
        runtime.add_function<&change>("change");
        runtime.add_function<&swap>("swap");
        runtime.add_function<&fail>("fail");
        runtime.add_function<&call_program>("call_program");
    }

    /// How the program ends in a debug and a release build. `use` runs before the end.
    void expect_result(const std::string_view source, const std::string_view description, const size_t block_count = 0, const std::function<void(runtime &)> &use = {}) {
        SCOPED_TRACE(source);

        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            runtime runtime;
            add_functions(runtime);
            const auto loaded = runtime.load(compile_source(std::string(declarations) + std::string(source), is_debug_build));
            ASSERT_TRUE(loaded) << loaded.error().front().text;
            const auto result = runtime.run();
            EXPECT_EQ(result ? "exit code " + std::to_string(*result) : result.error().what(), description);
            EXPECT_EQ(runtime.get_memory_usage().block_count, block_count);

            if (use) {
                use(runtime);
            }

            kept = nullptr;
        }
    }

    /// Every `check` in the statements must hold, and the number of them must be this one. No block may be left.
    void expect_checks(const std::string_view statements, const int32_t count, const std::string_view functions = "") {
        expect_result(std::string(functions) + "\nfunc test() { " + std::string(statements) + " }\ntest(); if (count != " + std::to_string(count) + ") { exit 1; }", "exit code 0");
    }
}

TEST(string_host_programs, parameters) {
    expect_checks("string s = create(12); check(get_size(s) == 7); check(s == \"text 12\"); check(get_size(null) == -1); check(get_size(\"é\") == 1); check(get_size(s + \"é\" + 1.5) == 11); check(get_size(5) == 1); ref string r := s; check(get_size(r) == 7); string[1] a = { s }; check(get_size(<- a[0]) == 7); check(a[0] == null);", 9);
    expect_checks("string s = create(1); check(are_equal(1, s, 1.5, create(1))); check(!are_equal(1, s, 1.5, create(2))); check(are_equal(1, \"a\" + 1, 0.0, \"a1\"));", 3);
}

TEST(string_host_programs, results) {
    expect_checks("check(create(1) == \"text 1\"); string s = give_back(create(2)); s = give_back(s); check(s == \"text 2\"); create(3); check(give_back(null) == null); check(give_back(\"literal\") == \"literal\"); check(lengthof(give_back(s) + give_back(s)) == 12);", 5);
}

TEST(string_host_programs, text_that_the_host_keeps) {
    expect_checks("keep(create(1)); string s = get_kept(); keep(null); check(s == \"text 1\"); check(get_kept() == null); keep(\"literal\"); keep(get_kept()); check(get_kept() == \"literal\"); keep(null);", 3);
    //a host that keeps the text of a variable of a module
    expect_result("string s = create(1); keep(s); s = create(2); if (get_kept() != \"text 1\") { exit 1; } s = null;", "exit code 0", 1, [](runtime &runtime) {
        EXPECT_EQ(runtime.end(), 0);
        EXPECT_EQ(kept.get_text(), "text 1");
    });
}

TEST(string_host_programs, arrays_and_references) {
    expect_checks("owned string[] lines <- read_lines(\"a.txt\"); check(lengthof(lines) == 3); check(lines[0] == \"a.txt\"); check(lines[1] == \"a.txt!\"); check(lines[2] == null); string last = create(1); replace_all(lines, last); check(last == null); check(lines[0] == \"text 1\" && lines[2] == \"text 1\"); string[2] pair = { create(5), \"b\" }; last = create(3); replace_all(pair, last); check(pair[1] == \"text 3\");", 7);
    expect_checks("check(read_lines(create(1))[1] == \"text 1!\"); string[2] names = swap({ create(1), \"b\" }); check(names[0] == \"b\"); check(names[1] == \"text 1\"); names = swap(names); check(names[0] == \"text 1\"); swap(names);", 4);
}

TEST(string_host_programs, structs) {
    expect_checks("person p = { name = create(1), id = 4 }; string[2] names = { \"a\", create(2) }; person q = change(p, names); check(q.name == \"text 2text 1\"); check(q.id == 4); check(p.name == \"text 1\"); check(names[1] == \"text 2\"); p = change(p, { null, \"x\" }); check(p.name == \"xtext 1\"); check(change({ name = \"n\", id = 1 }, names).name == \"text 2n\");", 6);
}

TEST(string_host_programs, call_of_the_program_inside_a_call_of_the_host) {
    expect_checks("string s = create(1); check(call_program(\"join\", s) == \"text 1own\"); check(call_program(\"again\", s) == \"text 1ownown\"); check(s == \"text 1\");", 3, "@preserve func join(string a, string b) -> string { return a + b; } @preserve func again(string a, string b) -> string { return call_program(\"join\", a + b); }");
}

TEST(string_host_programs, exception_of_the_host) {
    //the host still releases its parameter
    expect_result("\nfail(create(1));", "main.shade:30: The host does not want text 1.");
    expect_result("\nfail(null);", "main.shade:30: A value that is null is used.");
}

TEST(string_host_programs, end_of_the_program_inside_a_call_of_the_host) {
    //from then on nothing is released: the text that the host made, the argument, and the text of `stop`
    expect_result("@preserve func stop(string a, string b) -> string { string c = a + b; exit 7; }\nkeep(create(1)); call_program(\"stop\", create(2));", "exit code 7", 4);
    expect_result("@preserve func stop(string a, string b) -> string { i32 zero = 0; return a + (1 / zero); } call_program(\"stop\", create(2));", "main.shade:29: An integer is divided by zero.", 2);
}
