//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/host/host_type.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/value.hpp>

#include "../programs/compiled_source.hpp"

using shade::load_error_kind;
using shade::reference;
using shade::runtime;

namespace {
    struct point {
        int32_t x;
        int32_t y;
    };

    enum class color : uint8_t { red, green = 5 };

    struct shape {
        color kind;
        std::array<point, 2> corners;
        const double *scale;
        reference<shape> next;
        reference<const point> center;
    };

    struct large {
        std::array<int64_t, 5> values;
    };

    struct empty {
    };

    constexpr std::string_view types = R"(
struct shape { color kind; point[2] corners; const ptr f64 scale; ref shape next; const ref point center; }
struct point { i32 x; i32 y; }
struct large { i64[5] values; }
struct empty { }
enum u8 color { red, green = 5 }
)";

    void add_types(runtime &runtime) {
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        //the order of the fields does not matter
        runtime.add_struct<shape>("shape").field<&shape::next>("next").field<&shape::center>("center").field<&shape::kind>("kind").field<&shape::corners>("corners").field<&shape::scale>("scale");
        runtime.add_struct<large>("large").field<&large::values>("values");
        runtime.add_struct<empty>("empty");
        runtime.add_enum<color>("color");
    }

    /// The texts of all errors.
    std::string load(runtime &runtime, const std::string &source) {
        const auto loaded = runtime.load(compile_source(source));
        std::string text;

        if (!loaded) {
            for (const auto &error : loaded.error()) {
                text += std::to_string(static_cast<int>(error.kind)) + " " + error.path + ": " + error.text + "\n";
            }
        }

        return text;
    }

    std::string describe(const load_error_kind kind, const std::string &path, const std::string &text) {
        return std::to_string(static_cast<int>(kind)) + " " + path + ": " + text + "\n";
    }

    /// Runs the program with the types and this function.
    template <auto function>
    std::string run(const std::string &declaration, const std::string &code) {
        runtime runtime;
        add_types(runtime);
        runtime.add_function<function>("call");

        if (const auto errors = load(runtime, std::string(types) + "@external_host\nfunc call" + declaration + ";\n" + code); !errors.empty()) {
            return errors;
        }

        const auto result = runtime.run();

        return result ? std::to_string(*result) : result.error().what();
    }

    point turn(point value) {
        std::swap(value.x, value.y);
        return value;
    }

    color get_next(const color value) {
        return value == color::red ? color::green : color::red;
    }

    std::array<int32_t, 3> reverse(const std::array<int32_t, 3> values) {
        return {values[2], values[1], values[0]};
    }

    int32_t add_all(const std::array<std::array<int8_t, 3>, 2> values) {
        int32_t sum = 0;

        for (const auto &row : values) {
            for (const auto value : row) {
                sum = sum * 2 + value;
            }
        }

        return sum;
    }

    int32_t *find_second(int32_t *values) {
        return values + 1;
    }

    void change_pointer(int32_t **target, int32_t *value) {
        *target = value;
    }

    reference<point> find_largest(const reference<point> first, const reference<point> second) {
        return first->x > second->x ? first : second;
    }

    void increase(const reference<int32_t> value) {
        ++*value;
    }

    int32_t get_sum(const reference<const point> value) {
        return value->x + value->y;
    }

    bool is_null(const reference<point> value) {
        return !value && value == nullptr && value.get() == nullptr;
    }

    double get_area(const int8_t first, const shape value, const reference<const point> origin, const double last) {
        return first + (value.corners[1].x - origin->x) * (value.corners[1].y - origin->y) * *value.scale + (value.kind == color::green ? last : 0) + (value.next ? 1000 : 0) + value.center->x;
    }

    large increase_all(large value, const int32_t amount, const large other) {
        for (size_t index = 0; index < value.values.size(); ++index) {
            value.values[index] += amount + other.values[index];
        }

        return value;
    }

    empty get_empty(const empty value) {
        return value;
    }
}

TEST(host_types, structs) {
    EXPECT_EQ((run<&turn>("(point p) -> point", "func main() { point p = { x = 1, y = 2 }; point q = call(p); p = call(call(p)); exit q.x * 1000 + q.y * 100 + p.x * 10 + p.y; }")), "2112");
    EXPECT_EQ((run<&increase_all>("(large a, i32 b, large c) -> large", "func main() { large a = { values = { 1, 2, 3, 4, 5 } }; large b = call(a, 10, a); exit i32(b.values[0] * 100 + b.values[4] + a.values[4]); }")), "1225");
    EXPECT_EQ((run<&get_empty>("(empty a) -> empty", "struct outer { empty a; i8 b; } func main() { outer o; o.b = 5; o.a = call(o.a); exit i32(o.b); }")), "5");
}

TEST(host_types, enums) {
    EXPECT_EQ((run<&get_next>("(color c) -> color", "exit i32(call(color::red)) * 10 + i32(call(color::green));")), "50");
}

TEST(host_types, arrays) {
    EXPECT_EQ((run<&reverse>("(const i32[3] a) -> i32[3]", "i32[3] a = call({ 1, 2, 3 });\nexit a[0] * 100 + a[1] * 10 + a[2];")), "321");
    EXPECT_EQ((run<&add_all>("(i8[2][3] a) -> i32", "exit call({ { 1, 0, 0 }, { 0, 0, 1 } });")), "33");
}

TEST(host_types, pointers) {
    EXPECT_EQ((run<&find_second>("(ptr i32 a) -> ptr i32", "i32[3] a = { 1, 2, 3 };\ncall(a[0]) = 7;\nexit a[1] * 10 + call(a[1])[0];")), "73");
    EXPECT_EQ((run<&change_pointer>("(ptr ptr i32 a, ptr i32 b)", "i32 a = 4;\nptr i32 p := null;\ncall(p, a);\nexit p;")), "4");
}

TEST(host_types, references) {
    EXPECT_EQ((run<&find_largest>("(ref point a, ref point b) -> ref point", "func main() { point a = { x = 1, y = 0 }; point b = { x = 2, y = 0 }; ref point r := call(a, b); r.x = 0; call(a, b).y = 5; exit a.y * 10 + b.x + i32(r :== b) * 100; }")), "150");
    EXPECT_EQ((run<&increase>("(ref i32 a)", "i32 a = 4;\ncall(a);\nexit a;")), "5");
    EXPECT_EQ((run<&get_sum>("(const ref point p) -> i32", "exit call({ x = 3, y = 4 });")), "7");
    EXPECT_EQ((run<&is_null>("(ref point p) -> bool", "point p; exit i32(call(null)) * 10 + i32(call(p));")), "10");
}

TEST(host_types, null_reference_is_an_error_at_the_call) {
    EXPECT_EQ((run<&increase>("(ref i32 a)", "\ncall(null);")), "main.shade:10: A value that is null is used.");
    EXPECT_THROW((void) *reference<int32_t>(), shade::runtime_error);
}

TEST(host_types, types_inside_each_other) {
    EXPECT_EQ((run<&get_area>("(i8 a, shape b, const ref point c, f64 d) -> f64", R"(
func main() {
    f64 scale = 0.5;
    point origin = { x = 1, y = 2 };
    shape other = { kind = color::red, corners = { origin, origin }, scale := scale, next := null, center := origin };
    shape value = { kind = color::green, corners = { origin, { x = 5, y = 8 } }, scale := scale, next := other, center := origin };
    exit i32(call(-3, value, origin, 100.0));
})")), "1110");
}

TEST(host_types, functions_of_the_program) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load(runtime, std::string(types) + R"(
point stored;
@preserve func turn(point p, i8 factor) -> point { p.x *= i32(factor); return { x = p.y, y = p.x }; }
@preserve func next(color c) -> color { return c == color::red ? color::green : color::red; }
@preserve func find(ref point p, bool other) -> ref point { if (other) { return stored; } return p; }
@preserve func get_all(large a) -> i64[5] { a.values[0] = 9; return a.values; }
@preserve func get_first(const ptr i32 a) -> i32 { return a[0]; }
)"), "");
    ASSERT_EQ(runtime.run().value(), 0);

    point value = {.x = 1, .y = 2};
    const auto turned = runtime.find_function<point(point, int8_t)>("turn").value()(value, 3);
    EXPECT_EQ(turned.x, 2);
    EXPECT_EQ(turned.y, 3);
    EXPECT_EQ(value.x, 1);

    EXPECT_EQ(runtime.find_function<color(color)>("next").value()(color::red), color::green);

    const auto find = runtime.find_function<reference<point>(reference<point>, bool)>("find").value();
    EXPECT_EQ(find(value, false).get(), &value);
    find(nullptr, true)->x = 5;
    EXPECT_EQ(find(nullptr, true)->x, 5);
    EXPECT_FALSE(find(nullptr, false));

    const large values = {.values = {1, 2, 3, 4, 5}};
    EXPECT_EQ((runtime.find_function<std::array<int64_t, 5>(large)>("get_all").value()(values)), (std::array<int64_t, 5>{9, 2, 3, 4, 5}));
    EXPECT_EQ(values.values[0], 1);
    EXPECT_EQ(runtime.find_function<int32_t(const int32_t *)>("get_first").value()(&value.y), 2);

    //the types must be exactly the same
    EXPECT_FALSE(runtime.find_function<int32_t(int32_t *)>("get_first").has_value());
    EXPECT_FALSE((runtime.find_function<std::array<int64_t, 4>(large)>("get_all").has_value()));

    struct unknown {
    };
    EXPECT_FALSE(runtime.find_function<color(unknown)>("next").has_value());
}

TEST(host_types, instance_of_a_generic_struct) {
    runtime runtime;
    runtime.add_struct<point>("m::pair<i32>").field<&point::x>("first").field<&point::y>("second");
    runtime.add_function<&turn>("m::turn");
    ASSERT_EQ(load(runtime, "module m { struct pair<T> { T first; T second; } @external_host\nfunc turn(pair<i32> p) -> pair<i32>; }\nfunc main() { exit m::turn({ first = 1, second = 2 }).first; }"), "");
    EXPECT_EQ(runtime.run().value(), 2);
}

TEST(host_types, type_that_is_not_registered) {
    runtime missing;
    missing.add_function<&turn>("turn");
    missing.add_optional_function<&get_next>("next");
    const auto errors = load(missing, "struct point { i32 x; i32 y; }\n@external_host\nfunc turn(point p) -> point;");
    EXPECT_EQ(errors.find("The host has not registered"), std::string::npos) << errors;
    EXPECT_NE(errors.find(describe(load_error_kind::type_is_not_registered, "turn", "The function `turn` of the host uses the C++ type `(anonymous namespace)::point`, which is not registered.").substr(0, 60)), std::string::npos) << errors;
    EXPECT_NE(errors.find("The function `next` of the host uses the C++ type"), std::string::npos) << errors;

    runtime field;
    field.add_struct<shape>("shape").field<&shape::kind>("kind");
    EXPECT_NE(load(field, "struct shape { color kind; } enum u8 color { red }").find("The field `kind` of the struct `shape` has the C++ type"), std::string::npos);
}

TEST(host_types, type_that_the_program_does_not_have) {
    runtime runtime;
    runtime.add_struct<empty>("empty");
    runtime.add_enum<color>("m::color");
    EXPECT_EQ(load(runtime, "struct color { }"), describe(load_error_kind::type_is_unknown, "empty", "The program has no struct `empty`.") + describe(load_error_kind::type_is_unknown, "m::color", "The program has no enum `m::color`."));
}

TEST(host_types, optional_type_that_the_program_does_not_have) {
    runtime runtime;
    runtime.add_optional_struct<point>("m::point").field<&point::x>("x").field<&point::y>("y");
    runtime.add_optional_enum<color>("m::color");
    runtime.add_optional_function<&turn>("m::turn");
    runtime.add_optional_function<&get_next>("m::get_next");
    //the same names outside the module are other types
    ASSERT_EQ(load(runtime, "struct point { f64 x; } enum color { red }"), "");
    ASSERT_TRUE(runtime.run());
    EXPECT_THROW((void) runtime.create_object<point>(), std::logic_error);
    EXPECT_THROW((void) runtime.create_array<point>(2), std::logic_error);
    EXPECT_THROW((void) runtime.create_array<color>(2), std::logic_error);
    EXPECT_FALSE(runtime.find_function<point(point)>("m::turn"));
}

TEST(host_types, optional_type_that_the_program_has) {
    const auto add = [](runtime &runtime) {
        runtime.add_optional_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_optional_enum<color>("color");
        runtime.add_optional_function<&turn>("turn");
        runtime.add_optional_function<&get_next>("get_next");
    };

    runtime correct;
    add(correct);
    ASSERT_EQ(load(correct, R"(
struct point { i32 x; i32 y; }
enum u8 color { red, green = 5 }
@external_host func turn(point p) -> point;
@external_host func get_next(color c) -> color;
exit turn({ x = 1, y = 20 }).x + i32(get_next(color::red));
)"), "");
    EXPECT_EQ(correct.run(), 25);

    runtime different;
    add(different);
    EXPECT_EQ(load(different, "struct point { i32 x; f32 y; } enum color { red }"), describe(load_error_kind::struct_is_different, "point", "The field `y` of the struct `point` has the type `i32` in the host, and `f32` in the program.") + describe(load_error_kind::enum_is_different, "color", "The enum `color` has the integer type `u8` in the host, and `i32` in the program."));
}

TEST(host_types, optional_type_that_is_registered_wrongly) {
    runtime runtime;
    runtime.add_struct<point>("point");
    runtime.add_optional_enum<color>("color");
    EXPECT_THROW(runtime.add_optional_struct<point>("other"), std::logic_error);
    EXPECT_THROW(runtime.add_optional_struct<empty>("point"), std::logic_error);
    EXPECT_THROW(runtime.add_enum<color>("other"), std::logic_error);

    ASSERT_NE(load(runtime, ""), "");
    EXPECT_THROW(runtime.add_optional_struct<empty>("empty"), std::logic_error);
    enum class size : int32_t { small };
    EXPECT_THROW(runtime.add_optional_enum<size>("size"), std::logic_error);
}

TEST(host_types, differences) {
    const auto compare_point = [](const std::string &source) {
        runtime runtime;
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");

        return load(runtime, source);
    };
    const auto different = [](const std::string &text) { return describe(load_error_kind::struct_is_different, "point", text); };

    EXPECT_EQ(compare_point("struct point { i32 x; i32 y; }"), "");
    EXPECT_EQ(compare_point("struct point { i32 x; f32 y; }"), different("The field `y` of the struct `point` has the type `i32` in the host, and `f32` in the program."));
    EXPECT_EQ(compare_point("struct point { i32 y; i32 x; }"), different("The field `y` of the struct `point` is at offset 4 in the host, and at 0 in the program.") + different("The field `x` of the struct `point` is at offset 0 in the host, and at 4 in the program."));
    EXPECT_EQ(compare_point("struct point { i32 x; i32 z; i32 y; }"), different("The struct `point` has a size of 8 in the host, and of 12 in the program.") + different("The host has not registered the field `z` of the struct `point`.") + different("The field `y` of the struct `point` is at offset 4 in the host, and at 8 in the program."));
    EXPECT_EQ(compare_point("struct point { i32 x; }"), different("The struct `point` has a size of 8 in the host, and of 4 in the program.") + different("The struct `point` has no field `y` in the program."));

    runtime other_enum;
    other_enum.add_enum<color>("color");
    EXPECT_EQ(load(other_enum, "enum color { red }"), describe(load_error_kind::enum_is_different, "color", "The enum `color` has the integer type `u8` in the host, and `i32` in the program."));
}

TEST(host_types, alignment) {
    struct bytes {
        std::array<uint8_t, 8> values;
    };

    runtime runtime;
    runtime.add_struct<bytes>("number").field<&bytes::values>("values");
    EXPECT_EQ(load(runtime, "struct number { u64 values; }"), describe(load_error_kind::struct_is_different, "number", "The struct `number` has an alignment of 1 in the host, and of 8 in the program.") + describe(load_error_kind::struct_is_different, "number", "The field `values` of the struct `number` has the type `u8[8]` in the host, and `u64` in the program."));
}

TEST(host_types, struct_that_must_be_released) {
    const std::string source = "struct point { i32 x; i32 y; destructor() { } } @external_host\nfunc use(point a, ref point b) -> point[2]; @preserve func get(point a) { }";
    const auto get_error = [](const std::string &type) { return describe(load_error_kind::struct_is_different, "use", "The function `use` of the host passes the type `" + type + "`. It must be released, so the host must use a `shade::value` for it."); };

    runtime runtime;
    runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
    runtime.add_function<+[](point, reference<point>) { return std::array<point, 2>(); }>("use");
    EXPECT_EQ(load(runtime, source), get_error("point") + get_error("point[2]"));

    shade::runtime other;
    other.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
    other.add_function<+[](shade::value<point>) { }>("use");
    EXPECT_EQ(load(other, "struct point { i32 x; i32 y; } @external_host\nfunc use(point a);"), describe(load_error_kind::struct_is_different, "use", "The function `use` of the host passes the type `point`. It has nothing to release, so the host cannot use a `shade::value` for it."));

    shade::runtime correct;
    correct.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
    ASSERT_EQ(load(correct, "struct point { i32 x; i32 y; destructor() { } } @preserve func get(point a) { }"), "");
    EXPECT_FALSE(correct.find_function<void(point)>("get"));
    EXPECT_TRUE(correct.find_function<void(shade::value<point>)>("get"));
}

TEST(host_types, fixed_array_that_must_be_released) {
    using shade::owned_reference;
    using shade::value;

    constexpr std::string_view plain = "struct point { i32 x; i32 y; }\n";
    constexpr std::string_view released = "struct point { i32 x; i32 y; destructor() { } }\n";

    const auto load_with = [](const auto &add, const std::string_view type, const std::string &declaration) {
        runtime runtime;
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        add(runtime);

        return load(runtime, std::string(type) + "@external_host\n" + declaration);
    };
    const auto nothing_to_release = [](const std::string &type) { return describe(load_error_kind::struct_is_different, "use", "The function `use` of the host passes the type `" + type + "`. It has nothing to release, so the host cannot use a `shade::value` for it."); };

    const auto add_points = [](runtime &runtime) { runtime.add_function<+[](value<std::array<point, 2>> points) { return points; }>("use"); };
    EXPECT_EQ(load_with(add_points, released, "func use(point[2] a) -> point[2];"), "");
    EXPECT_EQ(load_with(add_points, plain, "func use(point[2] a) -> point[2];"), nothing_to_release("point[2]") + nothing_to_release("point[2]"));
    EXPECT_NE(load_with(add_points, released, "func use(point[3] a) -> point[3];").find("The host has not registered `use(point[3])`. It has `use(point[2])`."), std::string::npos);

    const auto add_plain_array = [](runtime &runtime) { runtime.add_function<+[](std::array<std::array<point, 2>, 3>) { }>("use"); };
    EXPECT_EQ(load_with(add_plain_array, plain, "func use(point[3][2] a);"), "");
    EXPECT_EQ(load_with(add_plain_array, released, "func use(point[3][2] a);"), describe(load_error_kind::struct_is_different, "use", "The function `use` of the host passes the type `point[3][2]`. It must be released, so the host must use a `shade::value` for it."));

    const auto add_objects = [](runtime &runtime) { runtime.add_function<+[](value<std::array<owned_reference<point>, 2>>) { }>("use"); };
    EXPECT_EQ(load_with(add_objects, plain, "func use(owned ref point[2] a);"), "");

    //nothing in these has an owner
    EXPECT_EQ(load_with([](runtime &runtime) { runtime.add_function<+[](value<std::array<int32_t, 2>>) { }>("use"); }, plain, "func use(i32[2] a);"), nothing_to_release("i32[2]"));
    EXPECT_EQ(load_with([](runtime &runtime) { runtime.add_function<+[](value<std::array<reference<point>, 2>>) { }>("use"); }, released, "func use(ref point[2] a);"), nothing_to_release("ref point[2]"));
    EXPECT_EQ(load_with([](runtime &runtime) { runtime.add_function<+[](value<std::array<point *, 2>>) { }>("use"); }, released, "func use(ptr point[2] a);"), nothing_to_release("ptr point[2]"));
    EXPECT_EQ(load_with([](runtime &runtime) { runtime.add_function<+[](value<std::array<shade::array<point>, 2>>) { }>("use"); }, released, "func use(point[2][] a);"), nothing_to_release("point[2][]"));

    runtime runtime;
    runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
    ASSERT_EQ(load(runtime, std::string(released) + "@preserve func get(point[2] a) { } @preserve func get_numbers(i32[2] a) { }"), "");
    EXPECT_TRUE(runtime.find_function<void(value<std::array<point, 2>>)>("get"));
    EXPECT_FALSE((runtime.find_function<void(std::array<point, 2>)>("get")));
    EXPECT_FALSE((runtime.find_function<void(value<std::array<point, 3>>)>("get")));
    EXPECT_FALSE((runtime.find_function<void(value<std::array<int32_t, 2>>)>("get_numbers")));
}

TEST(host_types, names_of_arrays) {
    using shade::array;
    using shade::owned_array;
    using shade::owned_reference;

    runtime runtime;
    runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
    ASSERT_EQ(load(runtime, R"(
struct point { i32 x; i32 y; }
@preserve func a(i32[] a, const i32[] b, owned i32[] c, owned const i32[] d) { }
@preserve func b(ref point[] a, const ref point[] b, owned ref point[] c) { }
@preserve func c(owned (ref point)[] a, owned (const ref point)[] b, owned (ptr i32)[] c) { }
@preserve func d(i32[][] a, owned i32[][] b, owned const i32[][] c, i32[][2] d, const i32[2][] e) { }
@preserve func e(const ref point[2] a, ptr point[] b, owned ref point[2][] c) { }
@preserve func f(owned ref point a) -> owned ref point[] { return null; }
)"), "");
    EXPECT_TRUE((runtime.find_function<void(array<int32_t>, array<const int32_t>, owned_array<int32_t>, owned_array<const int32_t>)>("a")));
    EXPECT_TRUE((runtime.find_function<void(array<reference<point>>, array<reference<const point>>, owned_array<owned_reference<point>>)>("b")));
    EXPECT_TRUE((runtime.find_function<void(owned_array<reference<point>>, owned_array<reference<const point>>, owned_array<int32_t *>)>("c")));
    EXPECT_TRUE((runtime.find_function<void(array<array<int32_t>>, owned_array<owned_array<int32_t>>, owned_array<const owned_array<const int32_t>>, array<std::array<int32_t, 2>>, std::array<array<const int32_t>, 2>)>("d")));
    EXPECT_TRUE((runtime.find_function<void(std::array<reference<const point>, 2>, array<point *>, shade::value<std::array<owned_array<owned_reference<point>>, 2>>)>("e")));
    EXPECT_TRUE((runtime.find_function<owned_array<owned_reference<point>>(owned_reference<point>)>("f")));
    EXPECT_FALSE((runtime.find_function<void(owned_array<int32_t>, array<const int32_t>, owned_array<int32_t>, owned_array<const int32_t>)>("a")));
}

TEST(host_types, constant_field) {
    struct part {
        const int32_t id;
        const std::array<color, 2> colors;
        const reference<point> place;
    };

    const auto get_errors = [](const std::string_view source) {
        runtime runtime;
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_enum<color>("color");
        runtime.add_struct<part>("part").field<&part::id>("id").field<&part::colors>("colors").field<&part::place>("place");

        return load(runtime, "struct point { i32 x; i32 y; } enum u8 color { red, green = 5 }\n" + std::string(source));
    };

    EXPECT_EQ(get_errors("struct part { const i32 id; const color[2] colors; ref point place; }"), "");
    EXPECT_NE(get_errors("struct part { i32 id; const color[2] colors; ref point place; }").find("has the type `const i32` in the host, and `i32` in the program."), std::string::npos);
}

TEST(host_types, wrong_use) {
    runtime runtime;
    auto registration = runtime.add_struct<point>("point");
    registration.field<&point::x>("x");
    EXPECT_THROW(registration.field<&point::y>("x"), std::logic_error);
    EXPECT_THROW(runtime.add_struct<large>("point"), std::logic_error);
    EXPECT_THROW(runtime.add_struct<point>("other"), std::logic_error);
    EXPECT_THROW(runtime.add_enum<color>("point"), std::logic_error);

    registration.field<&point::y>("y");
    ASSERT_EQ(load(runtime, "struct point { i32 x; i32 y; }"), "");
    EXPECT_THROW(registration.field<&point::y>("z"), std::logic_error);
    EXPECT_THROW(runtime.add_struct<large>("large"), std::logic_error);
    EXPECT_THROW(runtime.add_enum<color>("color"), std::logic_error);
}

TEST(host_types, pointer_or_reference_to_an_array_does_not_exist) {
    using array = std::array<int32_t, 2>;

    static_assert(shade::host_type<array>::exists);
    static_assert(shade::host_type<std::array<int32_t *, 2>>::exists);
    static_assert(shade::host_type<std::array<reference<int32_t>, 2>>::exists);
    static_assert(!shade::host_type<array *>::exists);
    static_assert(!shade::host_type<const array *>::exists);
    static_assert(!shade::host_type<reference<array>>::exists);
    static_assert(!shade::host_type<reference<const array>>::exists);
}
