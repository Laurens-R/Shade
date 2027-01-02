//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstdint>
#include <functional>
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
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::function;
using shade::owned_array;
using shade::owned_function;
using shade::owned_reference;
using shade::reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

//see /docs/runtime/host-interface.md#what-a-release-build-removes
namespace {
    /// The numbers of the destructors in Shade that have run.
    std::string released;

    void note(const int32_t id) {
        released += std::to_string(id) + " ";
    }

    struct point {
        int32_t x;
        int32_t y;
    };

    struct lamp {
        int32_t power;
    };

    /// Has a destructor in Shade.
    struct file {
        int32_t id;
        runtime_string name;
    };

    struct folder {
        int32_t id;
        owned_reference<file> first;
        owned_array<file> others;
    };

    /// Has constructors in Shade.
    struct counter {
        int32_t count;
    };

    std::string get_logic_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const std::logic_error &error) {
            return error.what();
        }

        return "no error";
    }

    std::string get_removed_text(const std::string_view name, const std::string_view part) {
        return "runtime: the struct `" + std::string(name) + "` cannot be created: a release build does not keep this " + std::string(part) + " for the host. `@preserve` before the struct keeps it.";
    }

    std::string get_unreleasable_text(const std::string_view name) {
        return "runtime: the struct `" + std::string(name) + "` cannot be created: the program does not contain the function that releases it, because a release build removes what Shade does not use. `@preserve` before the struct keeps it.";
    }

    void add_types(runtime &runtime) {
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y");
        runtime.add_struct<file>("file").field<&file::id>("id").field<&file::name>("name");
        runtime.add_struct<folder>("folder").field<&folder::id>("id").field<&folder::first>("first").field<&folder::others>("others");
        runtime.add_struct<counter>("counter").field<&counter::count>("count");
        runtime.add_function<&note>("note");
    }

    constexpr std::string_view types = R"(
@external_host func note(i32 id);
struct point { i32 x; i32 y = 5; }
struct file { i32 id; string name; destructor() { note(id); } }
struct folder { i32 id; owned ref file first; owned file[] others; destructor() { note(id); } }
struct counter { i32 count; constructor() { count = 1; } constructor(i32 n) { count = n; } }
)";

    /// Statements for a constructor with a parameter `n`, which make it too large to be put at the place of its calls.
    const std::string large_statements = [] {
        std::string statements;

        for (int count = 0; count < 100; ++count) {
            statements += "n = n * 3 + n / (n * n + 1); ";
        }

        return "i32 first = n; " + statements + "n = first; ";
    }();

    /// Loads and runs a release build with these types.
    void start(runtime &runtime, const std::string_view source) {
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source), "");
        ASSERT_EQ(runtime.run(), 0);
    }
}

TEST(removed_functions, finding_a_function) {
    runtime runtime;
    start(runtime, std::string(types) + "func unused() -> i32 { return 1; } func replaced() -> i32 { return 2; } @preserve func kept() -> i32 { return helper() + 3; } func helper() -> i32 { return 4; } i32 a = replaced();");

    EXPECT_FALSE(runtime.find_function<int32_t()>("unused"));
    EXPECT_FALSE(runtime.find_function<int32_t()>("replaced"));
    ASSERT_TRUE(runtime.find_function<int32_t()>("kept"));
    EXPECT_EQ(runtime.find_function<int32_t()>("kept").value()(), 7);
}

//a private function stays, but it has no path for the host
TEST(removed_functions, finding_a_private_function) {
    runtime runtime;
    start(runtime, std::string(types) + "@preserve private func hidden() -> i32 { return 1; } @preserve func shown() -> i32 { return hidden(); }");

    EXPECT_FALSE(runtime.find_function<int32_t()>("hidden"));
    EXPECT_EQ(runtime.find_function<int32_t()>("shown").value()(), 1);
}

//the host cannot give a SIMD value, but it can use the rest of the struct. See /docs/compiler/code-generation/simd.md#host.
TEST(removed_functions, constructor_with_a_simd_value) {
    const std::string source = std::string(types) + R"(
@alias(simd128<f32>) struct four { f32 x; f32 y; f32 z; f32 w; }
@preserve struct lamp {
    i32 power;
    constructor() { power = 3; }
    constructor(simd128<i32> v) { power = simd_sum(v); }
    constructor(four v) { power = i32(v.x); }
    constructor(ref func(simd128<i32>) f) { power = 4; }
}
lamp used = lamp(simd128<i32>(2));
if (used.power != 8) { exit 1; }
)";

    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        runtime runtime;
        add_types(runtime);
        runtime.add_struct<lamp>("lamp").field<&lamp::power>("power");
        ASSERT_EQ(load_program(runtime, source, is_debug_build), "");
        ASSERT_EQ(runtime.run(), 0);

        EXPECT_EQ(runtime.create_value<lamp>()->power, 3);
    }
}

TEST(removed_functions, constructors_and_zero_values) {
    runtime runtime;
    start(runtime, types);

    const auto constructor_text = get_removed_text("counter", "constructor");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<counter>(5); }), constructor_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<counter>(); }), constructor_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<counter>(5); }), constructor_text);
    //one that the struct does not have at all
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<counter>(1.5); }), "runtime: the struct `counter` has no constructor with these parameters.");

    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<counter>(2); }), get_removed_text("counter", "zero value"));
    const auto zero_text = get_removed_text("point", "zero value");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<point>(); }), zero_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<point>(); }), zero_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<point>(2); }), zero_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<std::array<point, 2>>(2); }), zero_text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<std::array<point, 2>>(); }), zero_text);
    EXPECT_EQ(runtime.get_memory_usage().block_count, 0);

    //these need no function
    EXPECT_EQ(runtime.create_object<point>(point{.x = 1, .y = 2})->y, 2);
    EXPECT_EQ(runtime.create_array<point>({point{.x = 1, .y = 2}})[0].y, 2);
    EXPECT_EQ(runtime.create_array<int32_t>(2)[1], 0);
}

TEST(removed_functions, struct_that_the_host_could_not_release) {
    released.clear();
    runtime runtime;
    //the program uses the struct, but never gives it to the host
    start(runtime, std::string(types) + "func main() { owned ref file f := new file{ id = 1, name = null }; }");
    EXPECT_EQ(std::exchange(released, ""), "1 ");

    const auto text = get_unreleasable_text("file");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<file>(file{.id = 2}); }), text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<file>(file{.id = 2}); }), text);
    EXPECT_EQ(get_logic_error([&] {
        std::vector<file> files;
        files.push_back({.id = 2, .name = runtime.create_string("text")});
        (void) runtime.create_array<file>(std::move(files));
    }), text);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<file>(); }), get_removed_text("file", "zero value"));
    EXPECT_EQ(runtime.get_memory_usage().block_count, 0);
    EXPECT_EQ(released, "");
}

TEST(removed_functions, constructor_that_the_program_uses) {
    struct named {
        int32_t count;
        runtime_string name;
    };

    struct holder {
        owned_reference<file> content;
    };

    struct cursor {
        reference<holder> current;
    };

    const auto add = [](runtime &runtime) {
        add_types(runtime);
        runtime.add_struct<named>("named").field<&named::count>("count").field<&named::name>("name");
        runtime.add_struct<holder>("holder").field<&holder::content>("content");
        runtime.add_struct<cursor>("cursor").field<&cursor::current>("current");
        runtime.add_optional_function<+[](reference<counter>) {}>("give");
    };

    const std::string source = "@external_host func note(i32 id); struct point { i32 x; i32 y; } struct file { i32 id; string name; destructor() { note(id); } } struct folder { i32 id; owned ref file first; owned file[] others; }\n"
        "struct counter { i32 count; constructor(i32 n) { " + large_statements + "count = n; } }\n"
        "struct named { i32 count; string name; constructor(i32 n) { " + large_statements + "count = n; name = string(n); } }\n"
        "struct holder { owned ref file content; } holder root; root.content := new file{ id = 1, name = null };\n"
        "struct cursor { ref holder current; constructor(i32 n) { " + large_statements + "current := root; } }\n"
        "counter a = counter(1); counter b = counter(2); named c = named(3); named d = named(4); cursor e = cursor(5); cursor f = cursor(6);\n"
        "if (a.count + b.count + c.count + d.count != 10 || e.current.content.id != f.current.content.id) { exit 1; }\n";

    runtime unexchanged;
    add(unexchanged);
    ASSERT_EQ(load_program(unexchanged, source), "");
    ASSERT_EQ(unexchanged.run(), 0);
    const auto usage = unexchanged.get_memory_usage();
    //nothing to release, something to release, and a reference to something that the host could not release
    EXPECT_EQ(get_logic_error([&] { (void) unexchanged.create_object<counter>(7); }), get_removed_text("counter", "constructor"));
    EXPECT_EQ(get_logic_error([&] { (void) unexchanged.create_value<counter>(7); }), get_removed_text("counter", "constructor"));
    EXPECT_EQ(get_logic_error([&] { (void) unexchanged.create_object<named>(7); }), get_removed_text("named", "constructor"));
    EXPECT_EQ(get_logic_error([&] { (void) unexchanged.create_object<cursor>(7); }), get_removed_text("cursor", "constructor"));
    EXPECT_EQ(get_logic_error([&] { (void) unexchanged.create_value<cursor>(7); }), get_removed_text("cursor", "constructor"));
    EXPECT_EQ(unexchanged.get_memory_usage().block_count, usage.block_count);

    //the program gives the struct to the host
    runtime exchanged;
    add(exchanged);
    ASSERT_EQ(load_program(exchanged, source + "@external_host func give(ref counter c); give(a);"), "");
    ASSERT_EQ(exchanged.run(), 0);
    EXPECT_EQ(exchanged.create_object<counter>(7)->count, 7);
    EXPECT_EQ(exchanged.create_value<counter>(8)->count, 8);
    EXPECT_EQ(get_logic_error([&] { (void) exchanged.create_object<cursor>(7); }), get_removed_text("cursor", "constructor"));
}

//the host can then also take an object out of a field, and release it
TEST(removed_functions, object_that_is_moved_out_of_a_reference) {
    struct holder {
        owned_reference<file> content;
        owned_function<int32_t()> run;
    };

    struct cursor {
        reference<holder> current;
    };

    runtime runtime;
    add_types(runtime);
    runtime.add_struct<holder>("holder").field<&holder::content>("content").field<&holder::run>("run");
    runtime.add_struct<cursor>("cursor").field<&cursor::current>("current");
    runtime.add_function<+[](reference<cursor>) {}>("give");
    ASSERT_EQ(load_program(runtime, std::string(types) + "@external_host func give(ref cursor c); struct holder { owned ref file content; owned ref func() -> i32 run; } holder root; struct cursor { ref holder current; constructor(i32 n) { " + large_statements + "current := root; } }\nstring captured = \"text \" + string(1); root.content := new file{ id = 1, name = null }; root.run := [captured]() -> i32 { return i32(lengthof(captured)); }; captured = null; cursor a = cursor(1); cursor b = cursor(2); give(a);"), "");
    ASSERT_EQ(runtime.run(), 0);
    released.clear();

    {
        const auto made = runtime.create_object<cursor>(3);
        const auto moved = std::move(made->current->content);
        EXPECT_EQ(moved->id, 1);
        const auto moved_function = std::move(made->current->run);
        EXPECT_EQ(moved_function(), 6);
    }

    EXPECT_EQ(released, "1 ");
    EXPECT_EQ(runtime.get_memory_usage().block_count, 0);
    EXPECT_EQ(runtime.end(), 0);
}

TEST(removed_functions, function_types) {
    runtime runtime;
    add_types(runtime);
    runtime.add_function<+[](const function<int32_t(int32_t)>) {}>("give");
    ASSERT_EQ(load_program(runtime, std::string(types) + "@external_host func give(ref func(i32) -> i32 f); func unused(ref func(i64) f) { } give(null);"), "");
    ASSERT_EQ(runtime.run(), 0);

    EXPECT_EQ(runtime.create_function<int32_t(int32_t)>([](const int32_t number) { return number + 1; })(1), 2);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_function<void(int64_t)>([](int64_t) { }); }), "runtime: the program has no type `func(i64)` that the host can use. A release build only keeps a type that the program exchanges with the host. `@preserve` before a function with this type as a parameter or result keeps it, if the host can find the function.");
    EXPECT_EQ(runtime.get_memory_usage().block_count, 0);
}

TEST(removed_functions, function_value_that_the_host_keeps) {
    static std::optional<function<int32_t(int32_t)>> kept;

    use_program("@external_host func set_listener(ref func(i32) -> i32 listener); i32 total = 0; func on_key(i32 key) -> i32 { total += key; return total; } set_listener(on_key);", [](runtime &runtime) {
        runtime.add_function<+[](const function<int32_t(int32_t)> listener) { kept = listener; }>("set_listener");
    }, [](runtime &) {
        EXPECT_EQ((*kept)(3), 3);
        EXPECT_EQ((*kept)(4), 7);
    });
}

TEST(removed_functions, preserved_struct_that_shade_never_uses) {
    constexpr std::string_view source = R"(
@external_host func note(i32 id);
struct list<T> { owned T[] items; func add(T item) { owned T[] old <- items; u64 count = old :== null ? 0 : lengthof(old); items <- T[count + 1]; for (u64 i = 0; i < count; i++) { items[i] = old[i]; } items[count] = item; } }
struct part { i32 id = 3; destructor() { note(id); } }
func get_number(i32 n) -> i32 { return n * 10; }
@preserve struct box {
    i32 id;
    owned ref part first;
    list<i32> numbers;
    constructor() { id = 1; }
    constructor(i32 n, owned ref part p) { id = get_number(n); first <- p; numbers.add(n); numbers.add(n + 1); }
    destructor() { note(id); }
}
@preserve struct plain { i32 a = 7; string text; }
@preserve func get_last(ref box b) -> i32 { return b.numbers.items :== null ? -1 : b.numbers.items[lengthof(b.numbers.items) - 1]; }
func unused() { }
)";

    struct part {
        int32_t id;
    };

    struct list {
        owned_array<int32_t> items;
    };

    struct box {
        int32_t id;
        owned_reference<part> first;
        list numbers;
    };

    struct plain {
        int32_t a;
        runtime_string text;
    };

    const auto add = [](runtime &runtime) {
        runtime.add_function<&note>("note");
        runtime.add_struct<part>("part").field<&part::id>("id");
        runtime.add_struct<list>("list<i32>").field<&list::items>("items");
        runtime.add_struct<box>("box").field<&box::id>("id").field<&box::first>("first").field<&box::numbers>("numbers");
        runtime.add_struct<plain>("plain").field<&plain::a>("a").field<&plain::text>("text");
    };

    use_program(source, add, [](runtime &runtime) {
        released.clear();
        const auto get_last = runtime.find_function<int32_t(reference<box>)>("get_last").value();

        {
            //the struct of a field is preserved as well
            auto made = runtime.create_object<box>(2, runtime.create_object<part>());
            EXPECT_EQ(made->id, 20);
            EXPECT_EQ(made->first->id, 3);
            EXPECT_EQ(get_last(made.borrow()), 3);
            const auto zero = runtime.create_value<box>();
            EXPECT_EQ(zero->id, 1);
            const auto with_arguments = runtime.create_value<box>(4, owned_reference<part>());
            EXPECT_EQ(with_arguments->id, 40);
        }

        EXPECT_EQ(std::exchange(released, ""), "40 1 20 3 ");

        {
            const auto boxes = runtime.create_array<box>(2);
            boxes[0].id = 5;
            boxes[1].first = runtime.create_object<part>(part{.id = 6});
            const auto pair = runtime.create_value<std::array<part, 2>>();
            EXPECT_EQ((*pair)[1].id, 3);
        }

        EXPECT_EQ(std::exchange(released, ""), "3 3 1 6 5 ");

        EXPECT_EQ(runtime.create_object<plain>()->a, 7);
        EXPECT_EQ(runtime.create_value<plain>()->a, 7);
        EXPECT_EQ(runtime.create_array<plain>(3)[2].a, 7);
        EXPECT_EQ(runtime.create_object<plain>(plain{.a = 1, .text = runtime.create_string("text")})->text.get_text(), "text");
    });
}

//nothing is preserved, so this only works because the program exchanges the types
TEST(removed_functions, objects_that_are_exchanged) {
    using make_function = owned_reference<file>(int32_t);
    using take_function = int32_t(owned_reference<file>, value<file>);

    struct exchanged_values {
        owned_reference<folder> kept;
        function<make_function> make;
        owned_function<take_function> take;
    };

    constexpr std::string_view source = R"(
@external_host func take_value(file a);
@external_host func make_value(i32 id) -> file;
@external_host func take_object(owned ref file a);
@external_host func give_back(owned ref file a) -> owned ref file;
@external_host func take_array(owned file[] a);
@external_host func make_array() -> owned ref file[];
@external_host func swap(file[2] a) -> file[2];
@external_host func keep(owned ref folder f);
@external_host func set_functions(ref func(i32) -> owned ref file make, owned ref func(owned ref file, file) -> i32 take);
@external_host func get_function() -> owned ref func(file) -> file;
func create(i32 id) -> file { return { id = id, name = "file " + string(id) }; }
func make(i32 id) -> owned ref file { file f <- create(id); return new file{ id = f.id + 1, name = f.name }; }
func main() {
    take_value(create(1));
    file made = make_value(2);
    take_object(new file{ id = 3, name = made.name });
    owned ref file returned <- give_back(new file{ id = 4, name = made.name + "!" });
    returned <- null;
    owned file[] files := { create(5), create(6) };
    take_array(<- files);
    owned ref file[] objects <- make_array();
    objects := null;
    file[2] pair = swap({ create(9), create(10) });
    if (pair[0].id != 10) { exit 1; }
    keep(new folder{ id = 11, first := new file{ id = 12, name = "a" + string(1) }, others := { create(13), create(14) } });
    string captured = "text " + string(5);
    set_functions(make, [captured](owned ref file a, file b) -> i32 { return a.id * 100 + b.id + i32(lengthof(captured)); });
    owned ref func(file) -> file changed <- get_function();
    file result = changed(create(20));
    if (result.id != 21 || result.name != "file 20") { exit 2; }
}
)";

    const auto add = [](runtime &runtime) {
        add_types(runtime);
        runtime.add_function<+[](const value<file> a) { EXPECT_EQ(a->name.get_text(), "file 1"); }>("take_value");
        runtime.add_function<+[](shade::runtime &owner, const int32_t id) { return owner.create_value<file>(file{.id = id, .name = owner.create_string("host")}); }>("make_value");
        runtime.add_function<+[](const owned_reference<file>) {}>("take_object");
        runtime.add_function<+[](owned_reference<file> a) { return a; }>("give_back");
        runtime.add_function<+[](const owned_array<file> a) { EXPECT_EQ(a[1].id, 6); }>("take_array");
        runtime.add_function<+[](shade::runtime &owner) {
            std::vector<owned_reference<file>> files;
            files.push_back(owner.create_object<file>(file{.id = 7, .name = owner.create_string("7")}));
            files.push_back(owner.create_object<file>(file{.id = 8, .name = owner.create_string("8")}));

            return owner.create_array<owned_reference<file>>(std::move(files));
        }>("make_array");
        runtime.add_function<+[](value<std::array<file, 2>> a) {
            std::swap((*a)[0].id, (*a)[1].id);

            return a;
        }>("swap");
        runtime.add_function<+[](shade::runtime &owner, owned_reference<folder> f) { owner.get_host_data<exchanged_values *>()->kept = std::move(f); }>("keep");
        runtime.add_function<+[](shade::runtime &owner, const function<make_function> make, owned_function<take_function> take) {
            auto &values = *owner.get_host_data<exchanged_values *>();
            values.make = make;
            values.take = std::move(take);
        }>("set_functions");
        runtime.add_function<+[](shade::runtime &owner) {
            return owner.create_function<value<file>(value<file>)>([](value<file> a) {
                ++a->id;

                return a;
            });
        }>("get_function");
    };

    const auto run = [&](const bool is_debug_build) {
        released.clear();
        runtime runtime;
        exchanged_values values;
        runtime.get_host_data<exchanged_values *>() = &values;
        add(runtime);
        EXPECT_EQ(load_program(runtime, std::string(types) + std::string(source), is_debug_build), "");
        EXPECT_EQ(runtime.run(), 0);
        released += "| ";

        //after `run`
        values.kept.reset();
        auto made = values.make(30);
        EXPECT_EQ(made->name.get_text(), "file 30");
        EXPECT_EQ(values.take(std::move(made), runtime.create_value<file>(file{.id = 2, .name = nullptr})), 3108);
        values.take.reset();
        EXPECT_EQ(runtime.get_memory_usage().block_count, 0);
        EXPECT_EQ(runtime.end(), 0);

        return released;
    };

    const auto expected = run(true);
    EXPECT_TRUE(expected.contains("| 11 14 13 12 ")) << expected;
    EXPECT_EQ(run(false), expected);
}
