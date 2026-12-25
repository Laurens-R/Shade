//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/function.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_function.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/runtime_string.hpp>

#include "compiled_source.hpp"

using shade::function;
using shade::owned_array;
using shade::owned_function;
using shade::owned_reference;
using shade::runtime;
using shade::runtime_string;

//function values that the host makes, and that programs use. See /docs/runtime/external-functions.md#creating-a-function.
namespace {
    using number_function = int32_t(int32_t);
    using action = void();

    struct large {
        std::array<int64_t, 5> values;
    };

    struct file {
        int32_t id;
    };

    /// The callables that have not been destroyed, and the numbers of those that have.
    int32_t alive_count = 0;
    std::vector<int32_t> destroyed;

    /// Has a number, and counts itself. A token that is moved from does not count any more.
    class numbered_token {
        private:
            std::optional<int32_t> p_number;

        public:
            explicit numbered_token(const int32_t number) : p_number(number) {
                alive_count++;
            }

            numbered_token(numbered_token &&other) noexcept : p_number(std::exchange(other.p_number, std::nullopt)) {
            }

            numbered_token &operator=(numbered_token &&) = delete;

            ~numbered_token() {
                if (p_number) {
                    alive_count--;
                    destroyed.push_back(*p_number);
                }
            }
    };

    /// Calls a function of Shade when it is destroyed.
    class shade_call {
        private:
            function<action> p_function;

        public:
            explicit shade_call(const function<action> function) : p_function(function) {
            }

            shade_call(shade_call &&other) noexcept : p_function(std::exchange(other.p_function, nullptr)) {
            }

            shade_call &operator=(shade_call &&) = delete;

            ~shade_call() noexcept(false) {
                if (p_function) {
                    p_function();
                }
            }
    };

    owned_function<number_function> create_adder(runtime &owner, const int32_t number) {
        return owner.create_function<number_function>([token = numbered_token(number), number](const int32_t value) {
            if (value == 13) {
                throw std::invalid_argument("The host does not want 13.");
            }

            return value + number;
        });
    }

    owned_function<action> create_action(runtime &owner, const int32_t number) {
        return owner.create_function<action>([token = numbered_token(number)] { destroyed.push_back(-1); });
    }

    owned_function<action> create_null() {
        return nullptr;
    }

    owned_function<action> create_with_end(runtime &owner, const int32_t number, const function<action> on_end) {
        return owner.create_function<action>([token = numbered_token(number), end = shade_call(on_end)] { });
    }

    owned_function<action> wrap(runtime &owner, const int32_t number, owned_function<action> inner, owned_reference<file> object, runtime_string text) {
        return owner.create_function<action>([token = numbered_token(number), inner = std::move(inner), object = std::move(object), text = std::move(text)] {
            inner();
            destroyed.push_back(object->id + static_cast<int32_t>(text.get_text().size()));
        });
    }

    owned_array<owned_function<number_function>> create_many(runtime &owner, const int32_t count) {
        std::vector<owned_function<number_function>> elements;

        for (int32_t index = 0; index < count; ++index) {
            elements.push_back(create_adder(owner, index));
        }

        return owner.create_array(std::move(elements));
    }

    /// Calls a function of Shade, which can call the same value again.
    owned_function<number_function> create_recursive(runtime &owner, const function<number_function> next) {
        return owner.create_function<number_function>([token = numbered_token(0), next](const int32_t number) { return number == 0 ? 0 : next(number - 1) + 1; });
    }

    template <size_t>
    using number_for = int64_t;

    template <typename indexes>
    struct many_parameters;

    /// Makes a function with this many parameters, which gives the sum, the first, second and last one, and their number.
    template <size_t... indexes>
    struct many_parameters<std::index_sequence<indexes...>> {
        static owned_function<large(number_for<indexes>...)> create(runtime &owner) {
            return owner.create_function<large(number_for<indexes>...)>([token = numbered_token(0)](const number_for<indexes>... numbers) {
                const std::array<int64_t, sizeof...(indexes)> values = {numbers...};

                return large{(numbers + ...), values[0], values[1], values.back(), static_cast<int64_t>(sizeof...(indexes))};
            });
        }
    };

    constexpr std::string_view declarations = R"(struct large { i64[5] values; } struct file { i32 id; destructor() { log(100 + id); } }
@external_host func log(i32 number);
@external_host func create_adder(i32 number) -> owned ref func(i32) -> i32;
@external_host func create_action(i32 number) -> owned ref func();
@external_host func create_null() -> owned ref func();
@external_host func create_with_end(i32 number, ref func() on_end) -> owned ref func();
@external_host func wrap(i32 number, owned ref func() inner, owned ref file object, string text) -> owned ref func();
@external_host func create_many(i32 count) -> (owned ref func(i32) -> i32)[];
@external_host func create_recursive(ref func(i32) -> i32 next) -> owned ref func(i32) -> i32;
struct holder { owned ref func() run; i32 id; }
)";

    /// The line of the first code after the declarations.
    constexpr auto first_line = 1 + std::ranges::count(declarations, '\n');

    void log(const int32_t number) {
        destroyed.push_back(number);
    }

    std::string describe_run(const std::string_view code, const bool is_debug_build) {
        destroyed.clear();
        std::string description;

        {
            runtime runtime;
            runtime.add_struct<large>("large").field<&large::values>("values");
            runtime.add_struct<file>("file").field<&file::id>("id");
            runtime.add_function<&log>("log");
            runtime.add_function<&create_adder>("create_adder");
            runtime.add_function<&create_action>("create_action");
            runtime.add_function<&create_null>("create_null");
            runtime.add_function<&create_with_end>("create_with_end");
            runtime.add_function<&wrap>("wrap");
            runtime.add_function<&create_many>("create_many");
            runtime.add_function<&create_recursive>("create_recursive");
            runtime.add_optional_function<&many_parameters<std::make_index_sequence<12>>::create>("create_with_12_parameters");
            runtime.add_optional_function<&many_parameters<std::make_index_sequence<40>>::create>("create_with_40_parameters");

            if (const auto loaded = runtime.load(compile_source(std::string(declarations) + std::string(code), is_debug_build)); !loaded) {
                return "load error: " + loaded.error().front().text;
            }

            const auto result = runtime.run();
            const auto ended = runtime.end();

            //only a program that has finished releases everything
            if (!result) {
                description = result.error().what();
            } else if (*result != 0) {
                description = "exit code " + std::to_string(*result);
            } else {
                description = ended ? "blocks " + std::to_string(runtime.get_memory_usage().block_count) + ", alive " + std::to_string(alive_count) : ended.error().what();
            }
        }

        EXPECT_EQ(alive_count, 0);

        return description;
    }

    /// The numbers are those that were logged or destroyed, in order. They do not count if there are none.
    void expect_end(const std::string_view code, const std::string_view description, const std::vector<int32_t> &numbers = {}) {
        SCOPED_TRACE(code);

        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            EXPECT_EQ(describe_run(code, is_debug_build), description);

            if (!numbers.empty()) {
                EXPECT_EQ(destroyed, numbers);
            }
        }
    }

    /// Runs the statements in `main`. No block or callable may be left.
    void expect_finished(const std::string_view statements, const std::vector<int32_t> &numbers = {}) {
        expect_end("func main() { " + std::string(statements) + " }", "blocks 0, alive 0", numbers);
    }

    /// The first line of the code is 0.
    std::string create_error(const int32_t line, const std::string_view text) {
        return "main.shade:" + std::to_string(first_line + line) + ": " + std::string(text);
    }

    /// Declares, makes and calls a function with this many parameters.
    std::string create_call_with_many_parameters(const int32_t count) {
        std::string types = "i64";
        std::string arguments = "1";

        for (int32_t index = 2; index <= count; ++index) {
            types += ", i64";
            arguments += ", " + std::to_string(index);
        }

        const auto create = "create_with_" + std::to_string(count) + "_parameters()";

        return "@external_host func " + create + " -> owned ref func(" + types + ") -> large;\nfunc main() { owned ref func(" + types + ") -> large f <- " + create + "; large l = f(" + arguments + "); foreach (i64 v in l.values) { log(i32(v)); } }";
    }
}

TEST(host_made_function_programs, calls) {
    expect_finished("owned ref func(i32) -> i32 f <- create_adder(3); log(f(4)); log(f(5)); ref func(i32) -> i32 g := f; log(g(6));", {7, 8, 9, 3});
    expect_finished("log(create_adder(3)(4));", {7, 3});
    expect_finished("create_adder(3);", {3});
    expect_finished("owned ref func() f <- create_null(); if (f :== null) { log(1); }", {1});
    //as an argument, next to a value of Shade with the same type
    expect_end("func call(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); } func main() { log(call(create_adder(3), 4)); log(call((i32 x) -> i32 { return x * 5; }, 4)); }", "blocks 0, alive 0", {7, 3, 20});
}

TEST(host_made_function_programs, moved_and_replaced) {
    expect_finished("owned ref func() a <- create_action(1); a <- create_action(2); log(10); owned ref func() b <- a; log(11); a <- create_action(3); b := null; log(12);", {1, 10, 11, 2, 12, 3});
    expect_end("func pass(owned ref func() f) -> owned ref func() { return f; } func take(owned ref func() f) { log(10); } func main() { owned ref func() a <- pass(create_action(1)); a(); take(<- a); log(11); }", "blocks 0, alive 0", {-1, 10, 1, 11});
    //replaced by a lambda of Shade, and the other way around
    expect_finished("i32 n = 5; owned ref func() a <- create_action(1); a := [n]() { log(n); }; a(); a <- create_action(2); a();", {1, 5, -1, 2});
}

TEST(host_made_function_programs, fields_and_elements) {
    expect_finished("owned ref holder h := new { run := null, id = 1 }; h.run <- create_action(1); h.run(); h.run <- create_action(2); log(10); h := null; log(11);", {-1, 1, 10, 2, 11});
    expect_finished("holder h = { run := null, id = 1 }; h.run <- create_action(1); holder g <- h; g.run(); log(10);", {-1, 10, 1});
    expect_finished("(owned ref func())[] list := { create_action(1), null, create_action(2) }; list[0] <- create_action(3); list[2](); list := null; log(10);", {1, -1, 2, 3, 10});
    expect_finished("owned holder[] list := holder[2]; list[1].run <- create_action(1); list[1].run(); list[1].run := null; log(10);", {-1, 1, 10});
    //a variable of a module is released by the end
    expect_end("owned ref func() kept; func main() { kept <- create_action(1); log(10); }", "blocks 0, alive 0", {10, 1});
    //used by a lambda of Shade
    expect_finished("owned ref func() a <- create_action(1); owned ref func() b := [ref a]() { a(); }; b(); log(10);", {-1, 10, 1});
}

TEST(host_made_function_programs, many_callables) {
    expect_end("func main() { (owned ref func(i32) -> i32)[] list <- create_many(100000); i64 sum = 0; foreach (ref func(i32) -> i32 f in list) { sum += f(1); } if (sum != 5000050000) { exit 1; } list[5] := null; list[99999] <- create_adder(1); }", "blocks 0, alive 0");
    EXPECT_EQ(destroyed.size(), 100'001);
    //also if the program does not release them
    expect_end("(owned ref func(i32) -> i32)[] list; func main() { list <- create_many(100000); exit 3; }", "exit code 3");
    EXPECT_EQ(destroyed.size(), 100'000);
    std::ranges::sort(destroyed);
    EXPECT_TRUE(std::ranges::adjacent_find(destroyed) == destroyed.end()) << "each one is destroyed once";
}

TEST(host_made_function_programs, many_parameters) {
    expect_end(create_call_with_many_parameters(12), "blocks 0, alive 0", {78, 1, 2, 12, 12, 0});
    expect_end(create_call_with_many_parameters(40), "blocks 0, alive 0", {820, 1, 2, 40, 40, 0});
}

TEST(host_made_function_programs, exceptions) {
    //the line of the call in Shade
    expect_end("func main() {\nowned ref func(i32) -> i32 f <- create_adder(3);\nf(12);\nf(13);\nlog(1); }", create_error(3, "The host does not want 13."), {3});
    expect_end("func call(ref func(i32) -> i32 f) {\nf(13); }\nfunc main() {\ncall(create_adder(3)); }", create_error(1, "The host does not want 13."), {3});
    //through two levels of the host and one of Shade
    expect_end("owned ref func(i32) -> i32 a; owned ref func(i32) -> i32 b;\nfunc main() { a <- create_adder(1);\nb <- create_recursive((i32 x) -> i32 {\nreturn a(x); });\nb(14); }", create_error(3, "The host does not want 13."));
    EXPECT_EQ(destroyed.size(), 2);
}

TEST(host_made_function_programs, exit_and_runtime_errors) {
    expect_end("owned ref func() kept; func main() { kept <- create_action(1); owned ref func() f <- create_action(2); exit 4; }", "exit code 4");
    EXPECT_EQ(destroyed.size(), 2);
    expect_end("func main() { owned ref func() f <- create_action(2); i32 zero = 0;\nlog(1 / zero); }", create_error(1, "An integer is divided by zero."), {2});
    //inside a function that the callable calls
    expect_end("func main() { owned ref func(i32) -> i32 f <- create_recursive((i32 x) -> i32 { exit 6; }); f(1); log(1); }", "exit code 6", {0});
    expect_end("func main() { i32 zero = 0; owned ref func(i32) -> i32 f <- create_recursive([zero](i32 x) -> i32 {\nreturn x / zero; });\nf(1); log(1); }", create_error(1, "An integer is divided by zero."), {0});
    //a value that is null
    expect_end("func main() { owned ref func() f <- create_null();\nf(); }", create_error(1, "A value that is null is used."));
}

TEST(host_made_function_programs, recursion) {
    constexpr std::string_view source = "owned ref func(i32) -> i32 f; func next(i32 x) -> i32 { return f(x); } func main() { f <- create_recursive(next); ";
    expect_end(std::string(source) + "log(f(100)); }", "blocks 0, alive 0", {100, 0});

    //the last call can be that of the host, which has no line, or that of Shade
    for (const bool is_debug_build : {true, false}) {
        EXPECT_TRUE(describe_run("owned ref func(i32) -> i32 f; func next(i32 x) -> i32 { return f(x + 2); } func main() { f <- create_recursive(next); f(1); }", is_debug_build).ends_with("There is no room left for another call."));
        EXPECT_EQ(destroyed, std::vector<int32_t>{0});
    }
}

TEST(host_made_function_programs, callable_that_owns_values_of_shade) {
    //the members are destroyed in the opposite order
    expect_finished("owned ref func() f <- wrap(1, create_action(2), new file{ id = 3 }, \"four\"); f(); log(10); f := null; log(11);", {-1, 7, 10, 103, 2, 1, 11});
    expect_finished("i32 n = 5; owned ref func() f <- wrap(1, [n]() { log(n); }, new file{ id = 3 }, string(n)); f <- wrap(2, <- f, new file{ id = 4 }, \"\"); f();", {5, 4, 4, 104, 103, 1, 2});
    //the program has ended, so nothing of Shade runs any more
    expect_end("owned ref func() f; func main() { f <- wrap(1, create_action(2), new file{ id = 3 }, string(5)); exit 3; }", "exit code 3");
    std::ranges::sort(destroyed);
    EXPECT_EQ(destroyed, (std::vector<int32_t>{1, 2}));
}

TEST(host_made_function_programs, destructor_that_calls_shade) {
    expect_finished("owned ref func() f <- create_with_end(1, () { log(5); }); f := null; log(6);", {5, 1, 6});
    //at each place that releases a value
    expect_finished("owned ref file a := new { id = 1 }; owned ref func() f <- create_with_end(1, () { owned ref file b := new { id = 2 }; log(5); }); log(6);", {6, 5, 102, 1, 101});
    expect_finished("ref func() end := () { log(5); }; (owned ref func())[] list := { create_with_end(0, end), create_with_end(1, end), create_with_end(2, end) }; list := null; log(6);", {5, 2, 5, 1, 5, 0, 6});
    //an error in it
    expect_end("func fail() { i32 zero = 0;\nlog(1 / zero); }\nfunc main() { owned ref func() f <- create_with_end(1, fail);\nf := null;\nlog(5); }", create_error(1, "An integer is divided by zero."), {1});
    expect_end("func fail() { exit 9; } func main() { owned ref func() f <- create_with_end(1, fail); f := null; log(5); }", "exit code 9", {1});
}

TEST(host_made_function_programs, destructor_that_releases_the_target) {
    constexpr std::string_view source = "owned ref holder owner; owned holder[] list; func release_all() { log(5); owner := null; list := null; }\nfunc main() { ";
    const auto lost = create_error(2, "The object that contains the target was released during the assignment.");
    //the old value of the field releases the object with the field
    expect_end(std::string(source) + "owner := new { run := null, id = 1 }; ref holder h := owner; h.run <- create_with_end(1, release_all);\nh.run <- create_action(2);\nlog(6); }", lost, {5, 1, 2});
    expect_end(std::string(source) + "owner := new { run := null, id = 1 }; ref holder h := owner; h.run <- create_with_end(1, release_all);\nh.run := () { };\nlog(6); }", lost, {5, 1});
    expect_end(std::string(source) + "list := holder[2]; holder[] h := list; h[1].run <- create_with_end(1, release_all);\nh[1].run <- create_action(2);\nlog(6); }", lost, {5, 1, 2});
    //nothing is stored after the release
    expect_end(std::string(source) + "owner := new { run := null, id = 1 }; ref holder h := owner; h.run <- create_with_end(1, release_all);\nh.run := null;\nlog(6); }", "blocks 0, alive 0", {5, 1, 6});
}
