//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/function.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_function.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/program_exit.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>
#include <shared/limits.hpp>

#include "counted_token.hpp"
#include "loaded_program.hpp"

using shade::function;
using shade::owned_array;
using shade::owned_function;
using shade::owned_reference;
using shade::reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

namespace {
    using number_function = int32_t(int32_t);
    using text_function = runtime_string(runtime_string);
    using action = void();

    struct point {
        int32_t x;
        int32_t y;
    };

    struct large {
        std::array<int64_t, 5> values;
    };

    /// Has a destructor in Shade, which counts.
    struct file {
        int32_t id;
    };

    struct holder {
        owned_function<action> run;
        int32_t id;
    };

    struct unregistered {
        int32_t x;
    };

    enum class color : uint8_t { red, green = 5 };

    constexpr std::string_view source = R"(
struct point { i32 x; i32 y; }
struct large { i64[5] values; }
@preserve struct file { i32 id; destructor() { released = released * 10 + id; } }
@preserve struct holder { owned ref func() run; i32 id; }
enum u8 color { red, green = 5 }
i32 released = 0;
owned ref func() kept;
@preserve func get_released() -> i32 { return released; }
@preserve func call(ref func(i32) -> i32 f, i32 x) -> i32 {
    return f(x);
}
@preserve func call_text(ref func(string) -> string f, string s) -> string { return f(s + "!"); }
@preserve func run(ref func() f) { f(); }
@preserve func take(owned ref func() f) { }
@preserve func keep(owned ref func() f) { kept <- f; }
@preserve func pass(owned ref func() f) -> owned ref func() { return f; }
@preserve func turn(ref func(point, i8) -> point f) -> i32 { point p = f({ x = 1, y = 2 }, -3); return p.x * 100 + p.y; }
@preserve func sum(ref func(large) -> large f) -> i64 { large l = f({ values = { 1, 2, 3, 4, 5 } }); i64 s = 0; foreach (i64 v in l.values) { s += v; } return s; }
@preserve func pass_file(ref func(file) -> file f, i32 id) -> i32 { file g = f({ id = id }); return g.id; }
@preserve func pass_owned(ref func(owned ref file, owned i32[]) -> owned ref file f) -> i32 { owned ref file g <- f(new file{ id = 7 }, { 1, 2, 3 }); return g.id; }
@preserve func pass_color(ref func(color) -> color f) -> color { return f(color::green); }
@preserve func pass_others(ref func(bool, char, f32, f64, u16, const ref point, ptr i32) -> f64 f) -> f64 { point p = { x = 4, y = 5 }; i32 n = 6; return f(true, 'é', 1.5, 2.25, 65535, p, n); }
@preserve func texts(ref func() -> string[2] f) -> string { string[2] s = f(); return s[0] + s[1]; }
@preserve func get_handler(ref func(ref func(i32) -> i32) -> owned ref func(i32) -> i32 f) -> i32 { i32 n = 3; owned ref func(i32) -> i32 g <- f((i32 x) -> i32 { return x * n; }); return g(5); }
@preserve func fail(i32 kind) { if (kind == 0) { exit 7; } i32 a = 1 / (kind - 1); }
@preserve func refer(ref func(const ref point) -> const ref point f) -> i32 { point p = { x = 4, y = 5 }; const ref point r := f(p); return r :== null ? -1 : r.x; }
)";

    /// The line of `return f(x);`.
    constexpr std::string_view call_line = "main.shade:11: ";

    void add_types(runtime &runtime) {
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_struct<large>("large").field<&large::values>("values");
        runtime.add_struct<file>("file").field<&file::id>("id");
        runtime.add_struct<holder>("holder").field<&holder::run>("run").field<&holder::id>("id");
        runtime.add_enum<color>("color");
    }

    template <typename type>
    function<type> find(const runtime &runtime, const std::string_view path) {
        return runtime.find_function<type>(path).value();
    }

    int32_t call(const runtime &runtime, const function<number_function> function, const int32_t number) {
        return find<int32_t(shade::function<number_function>, int32_t)>(runtime, "call")(function, number);
    }

    int32_t get_released(const runtime &runtime) {
        return find<int32_t()>(runtime, "get_released")();
    }

    void use(const std::function<void(runtime &)> &function) {
        use_program(source, &add_types, function);
    }

    /// Uses a program in a debug and a release build, and destroys the runtime afterwards without any other check.
    void use_until_the_end(const std::function<void(runtime &)> &function) {
        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            runtime runtime;
            add_types(runtime);
            ASSERT_EQ(load_program(runtime, source, is_debug_build), "");
            ASSERT_EQ(runtime.run(), 0);
            function(runtime);
        }
    }

    size_t count_blocks(const runtime &runtime) {
        return runtime.get_memory_usage().block_count;
    }

    template <typename error>
    std::string get_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const error &exception) {
            return exception.what();
        }

        return "no error";
    }

    std::string get_runtime_error(const std::function<void()> &function) {
        return get_error<shade::runtime_error>(function);
    }

    std::string get_logic_error(const std::function<void()> &function) {
        return get_error<std::logic_error>(function);
    }

    int32_t twice(const int32_t number) {
        return number * 2;
    }

    int32_t count_blocks_of(runtime &owner, const int32_t number) {
        return static_cast<int32_t>(count_blocks(owner)) + number;
    }

    /// Calls a function when the last one that has not been moved is destroyed.
    class end_action {
        private:
            /// Is a pointer, because the alignment of a `std::function` is too large on some platforms.
            std::unique_ptr<std::function<void()>> p_function;

        public:
            explicit end_action(std::function<void()> function) : p_function(std::make_unique<std::function<void()>>(std::move(function))) {
            }

            end_action(end_action &&) = default;

            end_action &operator=(end_action &&) = delete;

            ~end_action() {
                if (p_function != nullptr) {
                    (*p_function)();
                }
            }
    };

    /// Throws while it is moved to the block, or at the move that comes with that number.
    struct failing_move {
        counted_token token;
        int32_t *remaining_moves;

        explicit failing_move(token_counts &counts, int32_t &moves) : token(counts), remaining_moves(&moves) {
        }

        failing_move(failing_move &&other) : token(other.token), remaining_moves(other.remaining_moves) {
            if (--*remaining_moves < 0) {
                throw std::runtime_error("The callable cannot be moved.");
            }
        }

        void operator()() const {
        }
    };

    /// Is a template, because libc++ gives a `std::function` an alignment of 16 on x64, for which `create_function` does not compile.
    template <typename callable_type>
    void test_standard_function() {
        if constexpr (alignof(callable_type) <= shade::limits::maximum_external_alignment) {
            use([](runtime &runtime) {
                const std::string text = "a text that does not fit in the string itself";
                const callable_type with_data = [text](const int32_t number) { return static_cast<int32_t>(text.size()) + number; };
                EXPECT_EQ(call(runtime, runtime.create_function<number_function>(with_data).borrow(), 1), 46);
                EXPECT_EQ(with_data(1), 46);
            });

            use_until_the_end([](runtime &runtime) {
                const auto empty = runtime.create_function<number_function>(callable_type());
                EXPECT_EQ(get_runtime_error([&] { call(runtime, empty.borrow(), 1); }).substr(0, call_line.size()), call_line);
            });
        } else {
            GTEST_SKIP() << "The alignment is too large on this platform.";
        }
    }
}

TEST(function_creator, kinds_of_callables) {
    use([](runtime &runtime) {
        int32_t total = 0;
        const auto by_reference = runtime.create_function<number_function>([&total](const int32_t number) { total += number; return total; });
        ASSERT_TRUE(by_reference);
        EXPECT_EQ(call(runtime, by_reference.borrow(), 3), 3);
        EXPECT_EQ(by_reference(4), 7);
        EXPECT_EQ(total, 7);

        const int64_t large_number = 1'000'000'000'000;
        const std::string text = "a text that does not fit in the string itself";
        const auto by_value = runtime.create_function<number_function>([large_number, text](const int32_t number) { return static_cast<int32_t>(large_number / 1'000'000'000 + static_cast<int64_t>(text.size()) + number); });
        EXPECT_EQ(call(runtime, by_value.borrow(), 1), 1046);

        //it keeps what it changes
        const auto changing = runtime.create_function<number_function>([count = 0](const int32_t number) mutable { return count += number; });
        EXPECT_EQ(call(runtime, changing.borrow(), 1), 1);
        EXPECT_EQ(changing(5), 6);

        const auto only_movable = runtime.create_function<number_function>([pointer = std::make_unique<int32_t>(8)](const int32_t number) { return *pointer + number; });
        EXPECT_EQ(call(runtime, only_movable.borrow(), 1), 9);
        const auto without_data = runtime.create_function<number_function>([](const int32_t number) { return number + 1; });
        EXPECT_EQ(call(runtime, without_data.borrow(), 1), 2);
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(&twice).borrow(), 4), 8);
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(twice).borrow(), 5), 10);
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(std::negate<>()).borrow(), 5), -5);

        //a value of Shade can be called in C++, so it is a callable as well
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(without_data.borrow()).borrow(), 1), 2);
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(runtime.create_function<number_function>(&twice)).borrow(), 4), 8);
    });
}

//the conversion of a new value to a constant reference compiles in C++, but the value is gone after the call
static_assert(shade::refers_to_new_value<reference<const point>, point> && shade::refers_to_new_value<reference<const point>, const point>);
static_assert(shade::refers_to_new_value<reference<const double>, double> && shade::refers_to_new_value<reference<const double>, int32_t> && shade::refers_to_new_value<reference<const double>, int32_t &>);
static_assert(!shade::refers_to_new_value<reference<const point>, point &> && !shade::refers_to_new_value<reference<const point>, const point &> && !shade::refers_to_new_value<reference<point>, point &>);
static_assert(!shade::refers_to_new_value<reference<const point>, reference<const point>> && !shade::refers_to_new_value<reference<const point>, reference<point>> && !shade::refers_to_new_value<reference<const point>, std::nullptr_t>);
static_assert(!shade::refers_to_new_value<point, point> && !shade::refers_to_new_value<int32_t, int64_t> && !shade::refers_to_new_value<void, point>);

TEST(function_creator, result_is_a_reference) {
    use([](runtime &runtime) {
        using type = reference<const point>(reference<const point>);
        const auto refer = [&runtime](const owned_function<type> &function) { return find<int32_t(shade::function<type>)>(runtime, "refer")(function.borrow()); };
        point kept = {.x = 8, .y = 9};
        EXPECT_EQ(refer(runtime.create_function<type>([](const reference<const point> p) { return p; })), 4);
        EXPECT_EQ(refer(runtime.create_function<type>([&kept](reference<const point>) { return reference(kept); })), 8);
        EXPECT_EQ(refer(runtime.create_function<type>([&kept](reference<const point>) -> const point & { return kept; })), 8);
        EXPECT_EQ(refer(runtime.create_function<type>([&kept](shade::runtime &, reference<const point>) -> point & { return kept; })), 8);
        EXPECT_EQ(refer(runtime.create_function<type>([](reference<const point>) { return nullptr; })), -1);
    });
}

TEST(function_creator, standard_function) {
    test_standard_function<std::function<number_function>>();
}

TEST(function_creator, callable_that_receives_the_runtime) {
    use([](runtime &runtime) {
        shade::runtime *received = nullptr;
        const auto with_lambda = runtime.create_function<number_function>([&received](shade::runtime &owner, const int32_t number) { received = &owner; return number; });
        EXPECT_EQ(call(runtime, with_lambda.borrow(), 3), 3);
        EXPECT_EQ(received, &runtime);
        const auto blocks = static_cast<int32_t>(count_blocks(runtime));
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>(&count_blocks_of).borrow(), 1), blocks + 2);
        const auto text = runtime.create_function<text_function>([](shade::runtime &owner, const runtime_string &a) { return owner.create_string("<" + std::string(a.get_text()) + ">"); });
        EXPECT_EQ(find<runtime_string(function<text_function>, runtime_string)>(runtime, "call_text")(text.borrow(), runtime.create_string("a")).get_text(), "<a!>");
    });
}

TEST(function_creator, conversions_of_the_result) {
    use([](runtime &runtime) {
        //as for every call in C++
        EXPECT_EQ(call(runtime, runtime.create_function<number_function>([](const int64_t number) { return number == 3; }).borrow(), 3), 1);
        int32_t number = 0;
        find<void(function<action>)>(runtime, "run")(runtime.create_function<action>([&number] { return ++number; }).borrow());
        EXPECT_EQ(number, 1);
    });
}

TEST(function_creator, types) {
    use([](runtime &runtime) {
        const auto turned = runtime.create_function<point(point, int8_t)>([](const point p, const int8_t n) { return point{p.y + n, p.x}; });
        EXPECT_EQ(find<int32_t(function<point(point, int8_t)>)>(runtime, "turn")(turned.borrow()), -99);
        const auto doubled = runtime.create_function<large(large)>([](large l) { l.values[4] *= 2; return l; });
        EXPECT_EQ(find<int64_t(function<large(large)>)>(runtime, "sum")(doubled.borrow()), 20);

        using file_function = value<file>(value<file>);
        const auto changed = runtime.create_function<file_function>([](value<file> f) { f->id++; return f; });
        EXPECT_EQ(find<int32_t(function<file_function>, int32_t)>(runtime, "pass_file")(changed.borrow(), 1), 2);
        EXPECT_EQ(get_released(runtime), 2);
        //the one that is not returned is released as well
        const auto replaced = runtime.create_function<file_function>([](shade::runtime &owner, value<file>) { return owner.create_value<file>(file{4}); });
        EXPECT_EQ(find<int32_t(function<file_function>, int32_t)>(runtime, "pass_file")(replaced.borrow(), 3), 4);
        EXPECT_EQ(get_released(runtime), 234);

        using owned_function_type = owned_reference<file>(owned_reference<file>, owned_array<int32_t>);
        const auto owned = runtime.create_function<owned_function_type>([](owned_reference<file> f, const owned_array<int32_t> numbers) { f->id = static_cast<int32_t>(numbers.get_length()) + numbers[2]; return f; });
        EXPECT_EQ(find<int32_t(function<owned_function_type>)>(runtime, "pass_owned")(owned.borrow()), 6);

        using others = double(bool, char32_t, float, double, uint16_t, reference<const point>, int32_t *);
        const auto all = runtime.create_function<others>([](const bool a, const char32_t b, const float c, const double d, const uint16_t e, const reference<const point> f, const int32_t *const g) { return a && b == U'é' && e == 65535 ? static_cast<double>(c) + d + f->y + *g : 0.0; });
        EXPECT_EQ(find<double(function<others>)>(runtime, "pass_others")(all.borrow()), 14.75);

        using strings = value<std::array<runtime_string, 2>>();
        const auto texts = runtime.create_function<strings>([](shade::runtime &owner) {
            auto result = owner.create_value<std::array<runtime_string, 2>>();
            (*result)[0] = owner.create_string("a");
            (*result)[1] = owner.create_string("b");
            return result;
        });
        EXPECT_EQ(find<runtime_string(function<strings>)>(runtime, "texts")(texts.borrow()).get_text(), "ab");

        //a function that receives a function, and gives one that uses it
        using handler = owned_function<number_function>(function<number_function>);
        const auto handlers = runtime.create_function<handler>([](shade::runtime &owner, const function<number_function> inner) { return owner.create_function<number_function>([inner](const int32_t number) { return inner(number) + 1; }); });
        EXPECT_EQ(find<int32_t(function<handler>)>(runtime, "get_handler")(handlers.borrow()), 16);
    });
}

TEST(function_creator, enum_as_a_result) {
    use([](runtime &runtime) {
        const auto pass = runtime.create_function<color(color)>([](const color value) { return value == color::green ? color::red : color::green; });
        EXPECT_EQ(find<color(function<color(color)>)>(runtime, "pass_color")(pass.borrow()), color::red);
    });

    use_until_the_end([](runtime &runtime) {
        const auto wrong = runtime.create_function<color(color)>([](color) { return static_cast<color>(3); });
        EXPECT_EQ(get_runtime_error([&] { find<color(function<color(color)>)>(runtime, "pass_color")(wrong.borrow()); }), "main.shade:22: No name of the enum has this value.");
    });
}

TEST(function_creator, constant_result_is_the_same_type) {
    use([](runtime &runtime) {
        const auto function = runtime.create_function<const int32_t(int32_t)>([](const int32_t number) { return number + 1; });
        EXPECT_EQ(function(1), 2);
    });
}

TEST(function_creator, releasing) {
    use([](runtime &runtime) {
        token_counts counts;
        const size_t before = count_blocks(runtime);

        const auto create = [&] {
            return runtime.create_function<action>([token = counted_token(counts)] { });
        };

        {
            const auto function = create();
            EXPECT_EQ(counts.get_alive(), 1);
            EXPECT_EQ(count_blocks(runtime), before + 1);
        }

        EXPECT_EQ(counts.get_alive(), 0);
        auto first = create();
        first.reset();
        EXPECT_EQ(counts.get_alive(), 0);
        //moved and replaced
        first = create();
        auto second = std::move(first);
        EXPECT_EQ(counts.get_alive(), 1);
        first = create();
        EXPECT_EQ(counts.get_alive(), 2);
        first = std::move(second);
        EXPECT_EQ(counts.get_alive(), 1);
        //released by a function of Shade, and given back by one
        first = find<owned_function<action>(owned_function<action>)>(runtime, "pass")(std::move(first));
        EXPECT_EQ(counts.get_alive(), 1);
        find<void(owned_function<action>)>(runtime, "take")(std::move(first));
        EXPECT_EQ(counts.get_alive(), 0);
        //a variable of Shade gets another one
        const auto keep = find<void(owned_function<action>)>(runtime, "keep");
        keep(create());
        keep(create());
        EXPECT_EQ(counts.get_alive(), 1);
        keep(nullptr);
        EXPECT_EQ(counts.get_alive(), 0);
        EXPECT_EQ(count_blocks(runtime), before);
    });
}

TEST(function_creator, elements_and_fields) {
    use([](runtime &runtime) {
        token_counts counts;
        const auto create = [&] { return runtime.create_function<action>([token = counted_token(counts)] { }); };

        {
            std::vector<owned_function<action>> elements;
            elements.push_back(create());
            elements.push_back(nullptr);
            elements.push_back(create());
            const auto functions = runtime.create_array(std::move(elements));
            EXPECT_EQ(counts.get_alive(), 2);
            functions[0] = create();
            EXPECT_EQ(counts.get_alive(), 2);
        }

        EXPECT_EQ(counts.get_alive(), 0);

        {
            const auto object = runtime.create_object<holder>();
            object->run = create();
            object->run = create();
            auto held = runtime.create_value<holder>();
            held->run = create();
            EXPECT_EQ(counts.get_alive(), 2);
        }

        EXPECT_EQ(counts.get_alive(), 0);
    });
}

TEST(function_creator, callable_that_owns_values_of_shade) {
    use([](runtime &runtime) {
        const size_t before = count_blocks(runtime);
        token_counts counts;

        {
            auto object = runtime.create_object<file>(file{1});
            auto held = runtime.create_value<file>(file{2});
            auto text = runtime.create_string("text");
            auto inner = runtime.create_function<action>([token = counted_token(counts)] { });
            auto numbers = runtime.create_array<int32_t>(3);
            const auto function = runtime.create_function<number_function>([object = std::move(object), held = std::move(held), text, inner = std::move(inner), numbers = std::move(numbers)](const int32_t number) {
                inner();
                return object->id + held->id + static_cast<int32_t>(text.get_text().size() + numbers.get_length()) + number;
            });
            EXPECT_EQ(call(runtime, function.borrow(), 100), 110);
            EXPECT_EQ(get_released(runtime), 0);
            EXPECT_EQ(counts.get_alive(), 1);
        }

        //the last member of the lambda is destroyed first
        EXPECT_EQ(get_released(runtime), 21);
        EXPECT_EQ(counts.get_alive(), 0);
        EXPECT_EQ(count_blocks(runtime), before);

        //Shade releases it, so its loop runs inside another one
        find<void(owned_function<action>)>(runtime, "take")(runtime.create_function<action>([object = runtime.create_object<file>(file{3}), token = counted_token(counts)] { }));
        EXPECT_EQ(get_released(runtime), 213);
        EXPECT_EQ(counts.get_alive(), 0);
    });
}

TEST(function_creator, destructor_that_calls_shade) {
    use([](runtime &runtime) {
        int32_t result = 0;
        const auto keep = find<void(owned_function<action>)>(runtime, "keep");
        const auto create = [&](const int32_t number) {
            return runtime.create_function<action>([end = end_action([&runtime, &result, number] { result = result * 10 + call(runtime, runtime.create_function<number_function>(&twice).borrow(), number); })] { });
        };

        create(1).reset();
        EXPECT_EQ(result, 2);
        find<void(owned_function<action>)>(runtime, "take")(create(2));
        EXPECT_EQ(result, 24);
        keep(create(3));
        keep(nullptr);
        EXPECT_EQ(result, 246);
        //it replaces the variable that is being replaced
        keep(runtime.create_function<action>([end = end_action([&] { keep(create(4)); })] { }));
        keep(nullptr);
        keep(nullptr);
        EXPECT_EQ(result, 2468);
    });
}

TEST(function_creator, destructor_that_ends_the_program) {
    for (const int32_t kind : {0, 1}) {
        SCOPED_TRACE(kind);
        token_counts counts;

        use_until_the_end([&](runtime &runtime) {
            const auto fail = [&runtime, kind] {
                try {
                    find<void(int32_t)>(runtime, "fail")(kind);
                } catch (...) {
                }
            };

            const auto check = [&](const std::function<void()> &function) {
                if (kind == 0) {
                    EXPECT_THROW(function(), shade::program_exit);
                } else {
                    EXPECT_EQ(get_runtime_error(function), "main.shade:26: An integer is divided by zero.");
                }
            };

            const auto other = runtime.create_function<action>([token = counted_token(counts)] { });
            auto failing = runtime.create_function<action>([token = counted_token(counts), end = end_action(fail)] { });
            check([&] { find<void(owned_function<action>)>(runtime, "take")(std::move(failing)); });
            EXPECT_EQ(counts.get_alive(), 1) << "only the other one is left";
            check([&] { (void) runtime.create_function<action>([token = counted_token(counts)] { }); });
            EXPECT_EQ(counts.get_alive(), 1);
        });

        EXPECT_EQ(counts.get_alive(), 0);
    }
}

TEST(function_creator, exceptions) {
    const auto expect_error = [](const std::function<int32_t(runtime &, int32_t)> &body, const std::string_view text) {
        token_counts counts;

        use_until_the_end([&](runtime &runtime) {
            const auto function = runtime.create_function<number_function>([&runtime, &body, token = counted_token(counts)](const int32_t number) { return body(runtime, number); });
            EXPECT_EQ(get_runtime_error([&] { call(runtime, function.borrow(), 1); }), std::string(call_line) + std::string(text));
            //every later call ends in the same way
            EXPECT_EQ(get_runtime_error([&] { function(1); }), std::string(call_line) + std::string(text));
        });

        EXPECT_EQ(counts.get_alive(), 0);
    };

    expect_error([](runtime &, int32_t) -> int32_t { throw std::invalid_argument("The host does not want this."); }, "The host does not want this.");
    expect_error([](runtime &, int32_t) -> int32_t { throw 5; }, "A function of the host failed.");
    //a value of Shade that is null gives an exception as well
    expect_error([](runtime &, int32_t) -> int32_t { return reference<point>()->x; }, "A value that is null is used.");
}

TEST(function_creator, errors_of_shade_through_a_callable) {
    use_until_the_end([](runtime &runtime) {
        const auto function = runtime.create_function<number_function>([&runtime](const int32_t number) { find<void(int32_t)>(runtime, "fail")(number); return 0; });
        //the first error keeps its own line
        EXPECT_EQ(get_runtime_error([&] { call(runtime, function.borrow(), 1); }), "main.shade:26: An integer is divided by zero.");
    });

    use_until_the_end([](runtime &runtime) {
        const auto function = runtime.create_function<number_function>([&runtime](const int32_t number) {
            //the program has ended, also if the exception stops here
            try {
                find<void(int32_t)>(runtime, "fail")(number);
            } catch (const shade::program_exit &) {
            }

            return 5;
        });

        EXPECT_THROW(call(runtime, function.borrow(), 0), shade::program_exit);
        EXPECT_EQ(runtime.end(), 7);
    });
}

TEST(function_creator, called_by_the_host_itself) {
    use_until_the_end([](runtime &runtime) {
        const auto function = runtime.create_function<number_function>([](const int32_t number) {
            if (number == 0) {
                throw std::invalid_argument("Not 0.");
            }

            return number;
        });

        EXPECT_EQ(function(1), 1);
        //no place in the source belongs to this call
        EXPECT_EQ(get_runtime_error([&] { function(0); }), "Not 0.");
    });
}

TEST(function_creator, no_memory_left) {
    use([](runtime &runtime) {
        token_counts counts;
        const size_t before = count_blocks(runtime);
        const auto create = [&] { return runtime.create_function<action>([token = counted_token(counts), object = std::array<int64_t, 100>()] { }); };
        runtime.set_memory_limit(runtime.get_memory_usage().bytes + 100);
        EXPECT_EQ(get_runtime_error([&] { (void) create(); }), "There is no memory left.");
        EXPECT_EQ(counts.get_alive(), 0);
        EXPECT_EQ(count_blocks(runtime), before);
        //the program has not ended
        runtime.set_memory_limit(std::numeric_limits<size_t>::max());
        create()();
        EXPECT_EQ(counts.get_alive(), 0);
    });
}

TEST(function_creator, callable_that_cannot_be_moved) {
    use([](runtime &runtime) {
        const size_t before = count_blocks(runtime);
        const size_t bytes = runtime.get_memory_usage().bytes;

        for (int32_t moves = 0; ; ++moves) {
            SCOPED_TRACE(moves);
            token_counts counts;
            int32_t remaining = moves;
            const auto error = get_error<std::runtime_error>([&] { (void) runtime.create_function<action>(failing_move(counts, remaining)); });
            EXPECT_EQ(counts.get_alive(), 0);
            EXPECT_EQ(count_blocks(runtime), before);
            EXPECT_EQ(runtime.get_memory_usage().bytes, bytes);

            if (error == "no error") {
                //there is at least the move to the block
                EXPECT_GT(moves, 0);
                break;
            }

            EXPECT_EQ(error, "The callable cannot be moved.");
        }
    });
}

TEST(function_creator, wrong_use) {
    const auto create = [](runtime &runtime) { (void) runtime.create_function<action>([] { }); };

    runtime created;
    EXPECT_EQ(get_logic_error([&] { create(created); }), "runtime: this needs a program that has been loaded.");

    runtime loaded;
    add_types(loaded);
    ASSERT_EQ(load_program(loaded, source), "");
    EXPECT_EQ(get_logic_error([&] { create(loaded); }), "runtime: a function of the program can only be called after `run` has started.");
    ASSERT_EQ(loaded.run(), 0);

    EXPECT_EQ(get_logic_error([&] { (void) loaded.create_function<int64_t(int32_t)>([](int32_t) { return 0; }); }), "runtime: the program has no type `func(i32) -> i64` that the host can use. A release build only keeps a type that the program exchanges with the host. `@preserve` before a function with this type as a parameter or result keeps it, if the host can find the function.");
    EXPECT_EQ(get_logic_error([&] { (void) loaded.create_function<void(file)>([](file) { }); }), "runtime: a type in `func(file)` must be a `shade::value` if it must be released, and only then.");
    EXPECT_EQ(get_logic_error([&] { (void) loaded.create_function<point(value<point>, int8_t)>([](value<point> p, int8_t) { return *p; }); }), "runtime: a type in `func(point, i8) -> point` must be a `shade::value` if it must be released, and only then.");
    const auto unregistered_error = get_logic_error([&] { (void) loaded.create_function<void(unregistered)>([](unregistered) { }); });
    EXPECT_TRUE(unregistered_error.starts_with("runtime: the C++ type `")) << unregistered_error;
    EXPECT_TRUE(unregistered_error.ends_with("unregistered` is not registered.")) << unregistered_error;
    EXPECT_EQ(count_blocks(loaded), 0);

    ASSERT_EQ(loaded.end(), 0);
    EXPECT_EQ(get_logic_error([&] { create(loaded); }), "runtime: a function of the program cannot be called after `end`.");

    //without any function type for the host
    runtime other;
    ASSERT_EQ(load_program(other, "private func f(ref func() g) { }"), "");
    ASSERT_EQ(other.run(), 0);
    EXPECT_EQ(get_logic_error([&] { create(other); }), "runtime: the program has no type `func()` that the host can use. A release build only keeps a type that the program exchanges with the host. `@preserve` before a function with this type as a parameter or result keeps it, if the host can find the function.");
}

TEST(function_creator, functions_that_are_left_at_the_end) {
    token_counts counts;

    use_until_the_end([&](runtime &runtime) {
        auto kept = runtime.create_function<action>([token = counted_token(counts)] { });
        find<void(owned_function<action>)>(runtime, "keep")(runtime.create_function<action>([token = counted_token(counts)] { }));
        EXPECT_EQ(counts.get_alive(), 2);
        ASSERT_EQ(runtime.end(), 0);
        //only the variable of the module has been released
        EXPECT_EQ(counts.get_alive(), 1);
        EXPECT_THROW(kept(), std::logic_error);
        kept.reset();
        EXPECT_EQ(counts.get_alive(), 1);
    });

    EXPECT_EQ(counts.get_alive(), 0);

    for (const int32_t kind : {0, 1}) {
        SCOPED_TRACE(kind);

        use_until_the_end([&](runtime &runtime) {
            const auto kept = runtime.create_function<action>([token = counted_token(counts)] { });
            find<void(owned_function<action>)>(runtime, "keep")(runtime.create_function<action>([token = counted_token(counts)] { }));
            EXPECT_ANY_THROW(find<void(int32_t)>(runtime, "fail")(kind));
            EXPECT_EQ(counts.get_alive(), 2);
        });

        EXPECT_EQ(counts.get_alive(), 0);
    }
}

TEST(function_creator, callables_that_own_others_at_the_end) {
    token_counts counts;

    use_until_the_end([&](runtime &runtime) {
        //a chain, of which each one owns the one before it, and values with a destructor in Shade
        owned_function<action> chain;

        for (int32_t index = 0; index < 100; ++index) {
            chain = runtime.create_function<action>([token = counted_token(counts), next = std::move(chain), object = runtime.create_object<file>(file{index}), held = runtime.create_value<file>(file{index}), text = runtime.create_string("text")] { });
        }

        //two that release each other
        const auto shared = std::make_shared<owned_function<action>>();
        *shared = runtime.create_function<action>([token = counted_token(counts), shared] { });
        EXPECT_EQ(counts.get_alive(), 101);
        ASSERT_EQ(runtime.end(), 0);
        EXPECT_EQ(counts.get_alive(), 101);
        EXPECT_EQ(counts.destroyed + 101, counts.made);
    });

    EXPECT_EQ(counts.get_alive(), 0);
}

TEST(function_creator, destructor_that_uses_the_program_at_the_end) {
    size_t error_count = 0;

    use_until_the_end([&](runtime &runtime) {
        const auto run = find<void(function<action>)>(runtime, "run");
        const auto other = std::make_shared<owned_function<action>>(runtime.create_function<action>([] { }));

        const auto use_program = [&runtime, &error_count, run, other] {
            other->reset();

            for (const std::function<void()> &use : std::vector<std::function<void()>>{[&] { run(nullptr); }, [&] { (void) runtime.create_function<action>([] { }); }, [&] { (void) runtime.create_string("a"); }}) {
                error_count += get_logic_error(use) == "runtime: a function of the program cannot be called after `end`." ? 1 : 0;
            }
        };

        find<void(owned_function<action>)>(runtime, "keep")(runtime.create_function<action>([end = end_action(use_program)] { }));
        EXPECT_THROW(find<void(int32_t)>(runtime, "fail")(0), shade::program_exit);
    });

    EXPECT_EQ(error_count, 6);
}

TEST(function_creator, long_chain_of_callables) {
    token_counts counts;

    use_until_the_end([&](runtime &runtime) {
        owned_function<action> chain;

        for (size_t index = 0; index < 100'000; ++index) {
            chain = runtime.create_function<action>([token = counted_token(counts), next = std::move(chain)] { });
        }

        //each one starts a loop inside the one before it
        chain.reset();
        EXPECT_GT(counts.get_alive(), 0);
        EXPECT_LT(counts.get_alive(), 100'000);
        EXPECT_EQ(get_runtime_error([&] { find<int32_t()>(runtime, "get_released")(); }), "There is no room left for another call.");
    });

    EXPECT_EQ(counts.get_alive(), 0);
}
