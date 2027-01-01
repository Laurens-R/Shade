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
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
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

#include "loaded_program.hpp"

using shade::array;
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
    using text_function = runtime_string();

    struct point {
        int32_t x;
        int32_t y;
    };

    struct large {
        std::array<int64_t, 5> values;
    };

    struct handlers {
        function<number_function> first;
        owned_function<text_function> second;
        std::array<function<number_function>, 2> others;
    };

    /// The function type contains the struct itself.
    struct widget {
        int32_t id;
        owned_function<int32_t(reference<widget>)> click;
        function<owned_reference<widget>(owned_reference<widget>)> pass;
    };

    constexpr std::string_view source = R"(
@preserve struct point { i32 x; i32 y; }
struct large { i64[5] values; }
@preserve struct handlers { ref func(i32) -> i32 first; owned ref func() -> string second; (ref func(i32) -> i32)[2] others; }
struct widget { i32 id; owned ref func(ref widget) -> i32 click; ref func(owned ref widget) -> owned ref widget pass; }
func text(i32 n) -> string { return "text " + string(n); }
@preserve func twice(i32 x) -> i32 { return x * 2; }
@preserve func get_twice() -> ref func(i32) -> i32 { return twice; }
@preserve func get_null() -> ref func(i32) -> i32 { return null; }
@preserve func make(i32 n) -> owned ref func(i32) -> i32 { return [n](i32 x) -> i32 { return x + n; }; }
@preserve func make_text(i32 n) -> owned ref func() -> string { string s = text(n); return [s]() -> string { return s; }; }
@preserve func make_null() -> owned ref func(i32) -> i32 { return null; }
@preserve func make_counter() -> owned ref func() -> i32 { i32 n = 0; return [n]() -> i32 { n += 1; return n; }; }
@preserve func call(ref func(i32) -> i32 f, i32 x) -> i32 { return f :== null ? -1 : f(x); }
@preserve func take(owned ref func(i32) -> i32 f) -> i32 { return f :== null ? -1 : f(1); }
@preserve func take_text(owned ref func() -> string f) -> string { return f :== null ? "null" : f(); }
@preserve func is_same(ref func(i32) -> i32 a, ref func(i32) -> i32 b) -> bool { return a :== b; }
@preserve func give_back(owned ref func(i32) -> i32 f) -> owned ref func(i32) -> i32 { return f; }
@preserve func call_all((ref func(i32) -> i32)[] f) -> i32 { i32 sum = 0; foreach (ref func(i32) -> i32 g in f) { sum = sum * 10 + g(1); } return sum; }
func create<T>(i32 count) -> owned T[] { return T[count]; }
@preserve func make_array(i32 count) -> (owned ref func() -> string)[] {
    (owned ref func() -> string)[] f <- create<owned ref func() -> string>(count);
    for (i32 i = 0; i < count; i++) { f[i] <- make_text(i); }
    return f;
}
@preserve func take_array((owned ref func() -> string)[] f) -> string { return f[1](); }
@preserve func make_pair() -> (owned ref func() -> string)[2] { return { make_text(1), make_text(2) }; }
@preserve func take_pair((owned ref func() -> string)[2] f) -> string { return f[1](); }
@preserve func make_functions() -> (ref func(i32) -> i32)[2] { return { twice, null }; }
@preserve func take_functions((ref func(i32) -> i32)[2] f) -> i32 { return f[0](4) + (f[1] :== null ? 1 : 100); }
@preserve func make_handlers(i32 n) -> handlers { return { first := twice, second <- make_text(n), others = { twice, null } }; }
@preserve func take_handlers(handlers h) -> string { return h.second() + string(h.first(3)); }
@preserve func take_both(owned ref func() -> string f, handlers h) { }
@preserve func run_handlers(ref handlers h) -> string { return h.second() + string(h.first(3)); }
func get_id(ref widget w) -> i32 { return w.id; }
func pass(owned ref widget w) -> owned ref widget { w.id++; return w; }
@preserve func make_widget(i32 id) -> owned ref widget { return new widget{ id = id, click := [id](ref widget w) -> i32 { return w.id * 100 + id; }, pass := pass }; }
@preserve func make_owner() -> owned ref func(string, owned i32[], owned ref point, point, i8) -> string {
    string s = text(0);
    return [s](string a, owned i32[] b, owned ref point c, point d, i8 e) -> string { return s + a + string(lengthof(b)) + string(c.x) + string(d.y) + string(e); };
}
func turn(point p) -> point { return { x = p.y, y = p.x }; }
@preserve func get_turn() -> ref func(point) -> point { return turn; }
@preserve func make_large(i64 n) -> owned ref func(i64) -> large { return [n](i64 x) -> large { return { values = { n, x, n + x, 4, 5 } }; }; }
@preserve func make_strings() -> owned ref func(string) -> string[2] { string s = text(7); return [s](string a) -> string[2] { return { s, a }; }; }
@preserve func compose() -> ref func(owned ref func(i32) -> i32) -> owned ref func(i32) -> i32 { return give_back; }
@preserve func fail_in(i32 kind) -> owned ref func() { return [kind]() { if (kind == 0) { exit 7; } i32 a = 1 / (kind - 1); }; }
)";

    void add_types(runtime &runtime) {
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_struct<large>("large").field<&large::values>("values");
        runtime.add_struct<handlers>("handlers").field<&handlers::first>("first").field<&handlers::second>("second").field<&handlers::others>("others");
        runtime.add_struct<widget>("widget").field<&widget::id>("id").field<&widget::click>("click").field<&widget::pass>("pass");
    }

    template <typename type>
    function<type> find(const runtime &runtime, const std::string_view path) {
        return runtime.find_function<type>(path).value();
    }

    void use(const std::function<void(runtime &)> &function) {
        use_program(source, &add_types, function);
    }

    size_t count_blocks(const runtime &runtime) {
        return runtime.get_memory_usage().block_count;
    }

    std::string get_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const shade::runtime_error &error) {
            return error.what();
        }

        return "no error";
    }

    owned_function<text_function> make_text(const runtime &runtime, const int32_t number) {
        return find<owned_function<text_function>(int32_t)>(runtime, "make_text")(number);
    }
}

static_assert(!std::is_copy_constructible_v<owned_function<void()>> && !std::is_copy_assignable_v<owned_function<void()>>);
static_assert(std::is_nothrow_move_constructible_v<owned_function<void()>> && std::is_nothrow_move_assignable_v<owned_function<void()>>);
static_assert(std::is_trivially_copyable_v<function<void()>>);
//only `borrow` gives a function without an owner, and nothing becomes an owner by itself
static_assert(!std::is_convertible_v<owned_function<void()>, function<void()>> && !std::is_constructible_v<owned_function<void()>, function<void()>>);
static_assert(!std::is_convertible_v<owned_function<void()>, bool> && std::is_constructible_v<bool, owned_function<void()>>);
//a struct with an owner in it can only be passed as a value that is released
static_assert(!shade::host_type<handlers>::can_be_passed && shade::host_type<value<handlers>>::can_be_passed);

TEST(function_value, ordinary_function) {
    use([](const runtime &runtime) {
        const auto twice = find<function<number_function>()>(runtime, "get_twice")();
        ASSERT_TRUE(twice);
        EXPECT_EQ(twice(4), 8);
        EXPECT_EQ(find<int32_t(function<number_function>, int32_t)>(runtime, "call")(twice, 5), 10);
        //`find_function` gives the same value as the name of the function in Shade
        EXPECT_TRUE(find<bool(function<number_function>, function<number_function>)>(runtime, "is_same")(twice, find<number_function>(runtime, "twice")));
    });
}

TEST(function_value, null) {
    use([](const runtime &runtime) {
        const std::string null = "A value that is null is used.";
        const auto nothing = find<function<number_function>()>(runtime, "get_null")();
        EXPECT_FALSE(nothing);
        EXPECT_EQ(get_error([&] { nothing(1); }), null);
        EXPECT_EQ(get_error([] { function<void()>()(); }), null);
        EXPECT_EQ(find<int32_t(function<number_function>, int32_t)>(runtime, "call")(nullptr, 5), -1);
        EXPECT_TRUE(find<bool(function<number_function>, function<number_function>)>(runtime, "is_same")(nothing, {}));

        const auto owned = find<owned_function<number_function>()>(runtime, "make_null")();
        EXPECT_FALSE(owned);
        EXPECT_FALSE(owned.borrow());
        EXPECT_EQ(get_error([&] { owned(1); }), null);
        EXPECT_EQ(find<int32_t(owned_function<number_function>)>(runtime, "take")(nullptr), -1);
    });
}

TEST(owned_function, calling_and_borrowing) {
    use([](const runtime &runtime) {
        const auto add = find<owned_function<number_function>(int32_t)>(runtime, "make")(3);
        ASSERT_TRUE(add);
        EXPECT_EQ(add(4), 7);
        const auto borrowed = add.borrow();
        EXPECT_EQ(borrowed(5), 8);
        EXPECT_EQ(find<int32_t(function<number_function>, int32_t)>(runtime, "call")(borrowed, 6), 9);
        EXPECT_TRUE(find<bool(function<number_function>, function<number_function>)>(runtime, "is_same")(borrowed, add.borrow()));
        //the lambda keeps what it changes in its own copy
        const auto count = find<owned_function<int32_t()>()>(runtime, "make_counter")();
        EXPECT_EQ(count(), 1);
        EXPECT_EQ(count.borrow()(), 2);
        EXPECT_EQ(count(), 3);
    });
}

TEST(owned_function, releasing) {
    use([](runtime &runtime) {
        const size_t before = count_blocks(runtime);

        {
            //one without anything to release only has a block
            const auto add = find<owned_function<number_function>(int32_t)>(runtime, "make")(3);
            EXPECT_EQ(count_blocks(runtime), before + 1);
            //the lambda and its text
            const auto text = make_text(runtime, 1);
            EXPECT_EQ(count_blocks(runtime), before + 3);
            const auto result = text();
            EXPECT_EQ(result.get_text(), "text 1");
        }

        EXPECT_EQ(count_blocks(runtime), before);
        auto text = make_text(runtime, 2);
        text.reset();
        EXPECT_FALSE(text);
        EXPECT_EQ(count_blocks(runtime), before);
        text.reset();
        text = nullptr;
        EXPECT_EQ(count_blocks(runtime), before);
    });
}

TEST(owned_function, moving) {
    use([](const runtime &runtime) {
        const size_t before = count_blocks(runtime);
        auto first = make_text(runtime, 1);
        auto second = std::move(first);
        EXPECT_FALSE(first);
        EXPECT_EQ(get_error([&] { (void) first(); }), "A value that is null is used.");
        EXPECT_EQ(second().get_text(), "text 1");
        EXPECT_EQ(count_blocks(runtime), before + 2);
        //the old one is released
        second = make_text(runtime, 2);
        EXPECT_EQ(second().get_text(), "text 2");
        EXPECT_EQ(count_blocks(runtime), before + 2);
        first = std::move(second);
        EXPECT_FALSE(second);
        auto &same = first;
        first = std::move(same);
        EXPECT_EQ(first().get_text(), "text 2");
        first = nullptr;
        EXPECT_EQ(count_blocks(runtime), before);
    });
}

TEST(owned_function, given_to_shade) {
    use([](const runtime &runtime) {
        const size_t before = count_blocks(runtime);
        auto text = make_text(runtime, 1);
        EXPECT_EQ(find<runtime_string(owned_function<text_function>)>(runtime, "take_text")(std::move(text)).get_text(), "text 1");
        EXPECT_FALSE(text);
        EXPECT_EQ(count_blocks(runtime), before);

        auto add = find<owned_function<number_function>(int32_t)>(runtime, "make")(3);
        const auto address = add.borrow();
        add = find<owned_function<number_function>(owned_function<number_function>)>(runtime, "give_back")(std::move(add));
        EXPECT_EQ(add(1), 4);
        EXPECT_TRUE(find<bool(function<number_function>, function<number_function>)>(runtime, "is_same")(address, add.borrow()));
    });
}

TEST(owned_function, not_given_if_another_argument_has_been_moved) {
    use([](runtime &runtime) {
        const size_t before = count_blocks(runtime);
        auto object = runtime.create_value<handlers>();
        const auto moved = std::move(object);

        //the call has not begun, so C++ still releases the lambda
        const auto call = find<void(owned_function<text_function>, value<handlers>)>(runtime, "take_both");
        EXPECT_EQ(get_error([&] { call(make_text(runtime, 1), std::move(object)); }), "A value that is null is used.");
        EXPECT_EQ(count_blocks(runtime), before);
    });
}

TEST(owned_function, arrays) {
    use([](runtime &runtime) {
        const auto twice = find<number_function>(runtime, "twice");
        const auto call_all = find<int32_t(array<function<number_function>>)>(runtime, "call_all");
        std::vector functions = {twice, twice, twice};
        EXPECT_EQ(call_all(array(functions.data(), functions.size())), 222);
        const auto owned = runtime.create_array<function<number_function>>(functions);
        EXPECT_EQ(call_all(owned.borrow()), 222);
        //the zero value of an element is null
        EXPECT_FALSE(runtime.create_array<function<number_function>>(2)[1]);
        EXPECT_FALSE(runtime.create_array<owned_function<text_function>>(2)[1]);

        using texts = owned_array<owned_function<text_function>>;
        const auto made = find<texts(int32_t)>(runtime, "make_array")(3);
        EXPECT_EQ(made[2]().get_text(), "text 2");
        made[2] = nullptr;
        std::vector<owned_function<text_function>> elements;
        elements.push_back(make_text(runtime, 5));
        elements.push_back(make_text(runtime, 6));
        EXPECT_EQ(find<runtime_string(texts)>(runtime, "take_array")(runtime.create_array(std::move(elements))).get_text(), "text 6");
    });
}

TEST(owned_function, fixed_arrays) {
    use([](runtime &runtime) {
        using functions = std::array<function<number_function>, 2>;
        const auto made = find<functions()>(runtime, "make_functions")();
        EXPECT_EQ(made[0](5), 10);
        EXPECT_FALSE(made[1]);
        EXPECT_EQ(find<int32_t(functions)>(runtime, "take_functions")(made), 9);

        using pair = value<std::array<owned_function<text_function>, 2>>;
        const auto texts = find<pair()>(runtime, "make_pair")();
        EXPECT_EQ((*texts)[1]().get_text(), "text 2");
        auto other = runtime.create_value<std::array<owned_function<text_function>, 2>>();
        EXPECT_FALSE((*other)[0]);
        (*other)[1] = make_text(runtime, 8);
        EXPECT_EQ(find<runtime_string(pair)>(runtime, "take_pair")(std::move(other)).get_text(), "text 8");
    });
}

TEST(owned_function, fields) {
    use([](runtime &runtime) {
        auto made = find<value<handlers>(int32_t)>(runtime, "make_handlers")(1);
        EXPECT_EQ(made->first(4), 8);
        EXPECT_EQ(made->second().get_text(), "text 1");
        EXPECT_EQ(made->others[0](1), 2);
        EXPECT_FALSE(made->others[1]);
        //the old lambda is released
        made->second = make_text(runtime, 2);
        EXPECT_EQ(find<runtime_string(reference<handlers>)>(runtime, "run_handlers")(*made).get_text(), "text 26");
        EXPECT_EQ(find<runtime_string(value<handlers>)>(runtime, "take_handlers")(std::move(made)).get_text(), "text 26");

        const auto object = runtime.create_object<handlers>();
        EXPECT_FALSE(object->first);
        EXPECT_FALSE(object->second);
        object->first = find<number_function>(runtime, "twice");
        object->second = make_text(runtime, 3);
        EXPECT_EQ(find<runtime_string(reference<handlers>)>(runtime, "run_handlers")(object.borrow()).get_text(), "text 36");
    });
}

TEST(owned_function, function_type_with_the_struct_itself) {
    use([](const runtime &runtime) {
        auto object = find<owned_reference<widget>(int32_t)>(runtime, "make_widget")(4);
        EXPECT_EQ(object->click(object.borrow()), 404);
        //the function outlives the move of the object that has it
        const auto pass = object->pass;
        object = pass(std::move(object));
        EXPECT_EQ(object->click.borrow()(object.borrow()), 504);
    });
}

TEST(owned_function, strings_and_owned_types) {
    use([](runtime &runtime) {
        using type = runtime_string(runtime_string, owned_array<int32_t>, owned_reference<point>, point, int8_t);
        const auto join = find<owned_function<type>()>(runtime, "make_owner")();
        EXPECT_EQ(join(runtime.create_string(" a"), runtime.create_array<int32_t>(3), runtime.create_object<point>(point{1, 2}), {3, 4}, -5).get_text(), "text 0 a314-5");
        const auto changed = find<function<owned_function<number_function>(owned_function<number_function>)>()>(runtime, "compose")();
        EXPECT_EQ(changed(find<owned_function<number_function>(int32_t)>(runtime, "make")(3))(4), 7);
    });
}

TEST(owned_function, results_in_memory) {
    use([](runtime &runtime) {
        const auto turned = find<function<point(point)>()>(runtime, "get_turn")()({1, 2});
        EXPECT_EQ(turned.x, 2);
        EXPECT_EQ(turned.y, 1);
        const auto result = find<owned_function<large(int64_t)>(int64_t)>(runtime, "make_large")(10)(3);
        EXPECT_EQ(result.values, (std::array<int64_t, 5>{10, 3, 13, 4, 5}));
        const auto strings = find<owned_function<value<std::array<runtime_string, 2>>(runtime_string)>()>(runtime, "make_strings")()(runtime.create_string("b"));
        EXPECT_EQ((*strings)[0].get_text(), "text 7");
        EXPECT_EQ((*strings)[1].get_text(), "b");
    });
}

TEST(owned_function, after_the_end) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source, true), "");
    ASSERT_EQ(runtime.run(), 0);
    auto text = make_text(runtime, 1);
    const auto borrowed = text.borrow();
    ASSERT_EQ(runtime.end(), 0);
    EXPECT_THROW((void) text(), std::logic_error);
    EXPECT_THROW((void) borrowed(), std::logic_error);
    //the value was left, and does nothing now
    const size_t before = count_blocks(runtime);
    EXPECT_EQ(before, 2);
    text.reset();
    EXPECT_FALSE(text);
    EXPECT_EQ(count_blocks(runtime), before);
}

TEST(owned_function, after_exit_and_after_a_runtime_error) {
    for (const int32_t kind : {0, 1}) {
        SCOPED_TRACE(kind);
        runtime runtime;
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source), "");
        ASSERT_EQ(runtime.run(), 0);
        auto text = make_text(runtime, 1);
        const auto other = make_text(runtime, 2);
        const auto fail = find<owned_function<void()>(int32_t)>(runtime, "fail_in")(kind);

        const auto check = [&](const auto &call) {
            if (kind == 0) {
                EXPECT_THROW(call(), shade::program_exit);
            } else {
                EXPECT_EQ(get_error(call), "main.shade:47: An integer is divided by zero.");
            }
        };

        const size_t before = count_blocks(runtime);
        check([&] { fail(); });
        //every later call ends in the same way
        check([&] { (void) other(); });
        check([&] { (void) other.borrow()(); });
        text.reset();
        EXPECT_EQ(count_blocks(runtime), before);
        EXPECT_EQ(runtime.end().has_value(), kind == 0);
    }
}

namespace {
    /// `i64 a0, i64 a1, …`
    std::string create_parameters(const size_t count) {
        std::string parameters;

        for (size_t index = 0; index < count; ++index) {
            parameters += (index == 0 ? "i64 a" : ", i64 a") + std::to_string(index);
        }

        return parameters;
    }

    template <size_t index>
    using number_for = int64_t;

    /// Calls an ordinary function and a lambda with this many parameters, which receive different numbers.
    template <size_t... indexes>
    void check_parameter_count(std::index_sequence<indexes...>) {
        constexpr size_t count = sizeof...(indexes);
        SCOPED_TRACE(count);
        using type = int64_t(number_for<indexes>...);
        using large_type = large(number_for<indexes>...);
        const auto parameters = create_parameters(count);
        std::string sum = "0";

        for (size_t index = 0; index < count; ++index) {
            sum += " + a" + std::to_string(index) + " * " + std::to_string(index + 1);
        }

        const std::string types = [&] {
            std::string text;

            for (size_t index = 0; index < count; ++index) {
                text += index == 0 ? "i64" : ", i64";
            }

            return text;
        }();
        const std::string code = "struct large { i64[5] values; }\n"
            "func ordinary(" + parameters + ") -> i64 { return " + sum + "; }\n"
            "func ordinary_large(" + parameters + ") -> large { return { values = { " + sum + ", 2, 3, 4, 5 } }; }\n"
            "@preserve func get() -> ref func(" + types + ") -> i64 { return ordinary; }\n"
            "@preserve func get_large() -> ref func(" + types + ") -> large { return ordinary_large; }\n"
            "@preserve func make(i64 n) -> owned ref func(" + types + ") -> i64 { return [n](" + parameters + ") -> i64 { return n + " + sum + "; }; }\n"
            "@preserve func make_large(i64 n) -> owned ref func(" + types + ") -> large { return [n](" + parameters + ") -> large { return { values = { n + " + sum + ", 2, 3, 4, n } }; }; }\n";

        use_program(code, [](runtime &runtime) { runtime.add_struct<large>("large").field<&large::values>("values"); }, [](const runtime &runtime) {
            const int64_t expected = (0 + ... + (static_cast<int64_t>(indexes + 7) * static_cast<int64_t>(indexes + 1)));
            EXPECT_EQ(find<function<type>()>(runtime, "get")()(static_cast<int64_t>(indexes + 7)...), expected);
            EXPECT_EQ(find<owned_function<type>(int64_t)>(runtime, "make")(1000000)(static_cast<int64_t>(indexes + 7)...), expected + 1000000);
            EXPECT_EQ(find<function<large_type>()>(runtime, "get_large")()(static_cast<int64_t>(indexes + 7)...).values, (std::array<int64_t, 5>{expected, 2, 3, 4, 5}));
            EXPECT_EQ(find<owned_function<large_type>(int64_t)>(runtime, "make_large")(1000000)(static_cast<int64_t>(indexes + 7)...).values, (std::array<int64_t, 5>{expected + 1000000, 2, 3, 4, 1000000}));
        });
    }
}

TEST(owned_function, number_of_parameters) {
    check_parameter_count(std::make_index_sequence<0>());
    check_parameter_count(std::make_index_sequence<7>());
    check_parameter_count(std::make_index_sequence<8>());
    check_parameter_count(std::make_index_sequence<30>());
    check_parameter_count(std::make_index_sequence<31>());
    check_parameter_count(std::make_index_sequence<32>());
    check_parameter_count(std::make_index_sequence<40>());
}
