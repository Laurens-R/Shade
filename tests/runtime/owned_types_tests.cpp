//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/host/host_type.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/program_exit.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::array;
using shade::owned_array;
using shade::owned_reference;
using shade::reference;
using shade::runtime;
using shade::value;

namespace {
    /// Has a destructor in Shade.
    struct file {
        int32_t id;
    };

    struct folder {
        int32_t id;
        owned_reference<file> first;
        owned_array<file> others;
    };

    struct point {
        int32_t x;
    };

    //the destructor appends the number to `order`, and the number 99 ends the program
    constexpr std::string_view source = R"(
i64 order = 0;
struct point { i32 x; }
@preserve struct file {
    i32 id;
    destructor() {
        if (id == 99) { exit 7; }
        if (id == 98) { i32 zero = 0; id = 1 / zero; }
        order = order * 10 + i64(id);
    }
}
struct folder { i32 id; owned ref file first; owned file[] others; }
@preserve func get_order() -> i64 { i64 result = order; order = 0; return result; }
@preserve func make_object(i32 id) -> owned ref file { return new file{ id = id }; }
@preserve func make_array(i32 count) -> owned file[] {
    owned file[] files := file[count];
    for (i32 i = 0; i < count; i++) { files[i].id = i + 1; }
    return files;
}
@preserve func make_value(i32 id) -> file { return { id = id }; }
@preserve func take_object(owned ref file f) -> i32 { return f :== null ? -1 : f.id; }
@preserve func take_array(owned file[] f) -> i32 { return f :== null ? -1 : i32(lengthof(f)); }
@preserve func take_value(file f) -> i32 { return f.id; }
@preserve func borrow(file[] f) -> i32 { return f :== null ? -1 : f[0].id; }
@preserve func make_folder() -> folder { return { id = 1, first := new file{ id = 2 }, others <- make_array(2) }; }
@preserve func take_folder(folder f) -> i32 { return f.id; }
@preserve func make_pair(i32 id) -> file[2] { return { { id = id }, { id = id + 1 } }; }
@preserve func take_pair(file[2] f) -> i32 { return f[0].id * 100 + f[1].id; }
@preserve func make_grid() -> file[2][2] { return { make_pair(1), make_pair(3) }; }
@preserve func take_grid(file[2][2] f) -> i32 { return f[1][0].id; }
@preserve func make_objects() -> owned ref file[2] { return { new file{ id = 1 }, new file{ id = 2 } }; }
@preserve func take_objects(owned ref file[2] f) -> i32 { return f[1].id; }
@preserve func make_rows() -> owned file[2][] { return { make_array(2), null }; }
@preserve func take_rows(owned file[2][] f) -> i32 { return i32(lengthof(f[0])); }
@preserve func make_folders() -> folder[2] { return { make_folder(), { id = 3, first := null, others := null } }; }
@preserve func take_folders(i8 a, folder[2] f, i8 b) -> i32 { return f[0].first.id * 100 + f[1].id * 10 + i32(a + b); }
@preserve func sum(const i32[] numbers) -> i32 {
    i32 result = 0;
    foreach (i32 number in numbers) { result += number; }
    return result;
}
)";

    void add_types(runtime &runtime) {
        runtime.add_struct<file>("file").field<&file::id>("id");
        runtime.add_struct<folder>("folder").field<&folder::id>("id").field<&folder::first>("first").field<&folder::others>("others");
        runtime.add_struct<point>("point").field<&point::x>("x");
    }

    template <typename type>
    shade::function<type> find(const runtime &runtime, const std::string_view path) {
        return runtime.find_function<type>(path).value();
    }

    int64_t get_order(const runtime &runtime) {
        return find<int64_t()>(runtime, "get_order")();
    }

    void use(const std::function<void(runtime &)> &function) {
        use_program(source, &add_types, function);
    }

    std::string get_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const shade::runtime_error &error) {
            return error.get_text();
        }

        return "no error";
    }
}

static_assert(!std::is_copy_constructible_v<owned_reference<file>> && !std::is_copy_constructible_v<owned_array<file>> && !std::is_copy_constructible_v<value<file>>);
static_assert(!std::is_copy_assignable_v<owned_reference<file>> && !std::is_copy_assignable_v<owned_array<file>> && !std::is_copy_assignable_v<value<file>>);
static_assert(std::is_convertible_v<owned_array<file>, owned_array<const file>> && !std::is_convertible_v<owned_array<const file>, owned_array<file>>);
//Shade has no `owned const ref`
static_assert(!shade::host_type<owned_reference<const file>>::exists);
static_assert(std::is_convertible_v<array<int32_t>, array<const int32_t>> && !std::is_convertible_v<array<const int32_t>, array<int32_t>>);
//a value also has the address of the runtime, so it is no field or element
static_assert(!shade::host_type<value<file>>::exists && shade::host_type<value<file>>::can_be_passed);
static_assert(!shade::host_type<array<owned_reference<file>>>::exists && !shade::host_type<reference<std::array<file, 2>>>::exists);
//C++ would release its fields itself
static_assert(shade::host_type<folder>::exists && !shade::host_type<folder>::can_be_passed && shade::host_type<value<folder>>::can_be_passed);
static_assert(shade::host_type<std::array<folder, 2>>::exists && !shade::host_type<std::array<folder, 2>>::can_be_passed && shade::host_type<value<std::array<folder, 2>>>::can_be_passed);
static_assert(shade::host_type<std::array<owned_reference<file>, 2>>::exists && !shade::host_type<std::array<owned_reference<file>, 2>>::can_be_passed && shade::host_type<value<std::array<owned_reference<file>, 2>>>::can_be_passed);
//only a struct or array can be a value, and not in another array
static_assert(!shade::host_type<value<int32_t>>::can_be_passed && !shade::host_type<value<owned_reference<file>>>::can_be_passed && !shade::host_type<value<owned_array<file>>>::can_be_passed);
static_assert(!shade::host_type<value<value<file>>>::can_be_passed && !shade::host_type<std::array<value<file>, 2>>::can_be_passed);

TEST(owned_types, object) {
    use([](runtime &runtime) {
        auto object = find<owned_reference<file>(int32_t)>(runtime, "make_object")(5);
        ASSERT_TRUE(object);
        EXPECT_EQ(object->id, 5);
        EXPECT_EQ((*object).id, 5);
        EXPECT_EQ(object.borrow().get(), object.get());
        EXPECT_EQ(get_order(runtime), 0);
        object.reset();
        EXPECT_FALSE(object);
        EXPECT_EQ(get_order(runtime), 5);
        object.reset();
        EXPECT_EQ(get_order(runtime), 0);
    });
}

TEST(owned_types, moving_an_object) {
    use([](runtime &runtime) {
        const auto make = find<owned_reference<file>(int32_t)>(runtime, "make_object");
        auto first = make(1);
        auto second = std::move(first);
        EXPECT_FALSE(first);
        EXPECT_EQ(get_order(runtime), 0);
        //the old object is released
        second = make(2);
        EXPECT_EQ(get_order(runtime), 1);
        EXPECT_EQ(second->id, 2);
        second = nullptr;
        EXPECT_EQ(get_order(runtime), 2);
        EXPECT_EQ(find<int32_t(owned_reference<file>)>(runtime, "take_object")(make(3)), 3);
        EXPECT_EQ(get_order(runtime), 3);
        EXPECT_EQ(find<int32_t(owned_reference<file>)>(runtime, "take_object")(nullptr), -1);
    });
}

TEST(owned_types, array) {
    use([](runtime &runtime) {
        const auto make = find<owned_array<file>(int32_t)>(runtime, "make_array");

        {
            const auto files = make(3);
            ASSERT_EQ(files.get_length(), 3);
            EXPECT_EQ(files[2].id, 3);
            EXPECT_EQ(find<int32_t(array<file>)>(runtime, "borrow")(files.borrow()), 1);
            EXPECT_EQ(files.end() - files.begin(), 3);
        }

        //the last element first, as in Shade
        EXPECT_EQ(get_order(runtime), 321);
        EXPECT_EQ(find<int32_t(owned_array<file>)>(runtime, "take_array")(make(2)), 2);
        EXPECT_EQ(get_order(runtime), 21);
        EXPECT_EQ(find<int32_t(owned_array<file>)>(runtime, "take_array")(nullptr), -1);
        EXPECT_EQ(find<int32_t(array<file>)>(runtime, "borrow")(nullptr), -1);
        auto empty = make(0);
        EXPECT_TRUE(empty);
        EXPECT_EQ(empty.get_length(), 0);
        empty = make(1);
        EXPECT_EQ(get_order(runtime), 0);
        empty.reset();
        EXPECT_EQ(get_order(runtime), 1);
    });
}

TEST(owned_types, value) {
    use([](runtime &runtime) {
        const auto make = find<value<file>(int32_t)>(runtime, "make_value");

        {
            auto first = make(4);
            EXPECT_EQ(first->id, 4);
            first->id = 5;
            auto second = std::move(first);
            EXPECT_EQ((*second).id, 5);
            EXPECT_EQ(get_error([&] { (void) first->id; }), "A value that is null is used.");
            EXPECT_EQ(get_order(runtime), 0);
            second = make(6);
            EXPECT_EQ(get_order(runtime), 5);
        }

        EXPECT_EQ(get_order(runtime), 6);
        EXPECT_EQ(find<int32_t(value<file>)>(runtime, "take_value")(make(7)), 7);
        EXPECT_EQ(get_order(runtime), 7);
    });
}

TEST(owned_types, value_with_owners_in_it) {
    use([](runtime &runtime) {
        const auto make = find<value<folder>()>(runtime, "make_folder");

        {
            auto value = make();
            EXPECT_EQ(value->first->id, 2);
            EXPECT_EQ(value->others.get_length(), 2);
            value->first = nullptr;
            EXPECT_EQ(get_order(runtime), 2);
        }

        EXPECT_EQ(get_order(runtime), 21);
        EXPECT_EQ(find<int32_t(value<folder>)>(runtime, "take_folder")(make()), 1);
        EXPECT_EQ(get_order(runtime), 212);
    });
}

TEST(owned_types, fixed_array) {
    use([](runtime &runtime) {
        using pair = value<std::array<file, 2>>;
        const auto make = find<pair(int32_t)>(runtime, "make_pair");

        {
            auto first = make(1);
            EXPECT_EQ((*first)[1].id, 2);
            first->at(1).id = 3;
            auto second = std::move(first);
            EXPECT_EQ(get_error([&] { (void) first->size(); }), "A value that is null is used.");
            EXPECT_EQ(get_order(runtime), 0);
            second = make(5);
            EXPECT_EQ(get_order(runtime), 31);
        }

        //the last element first, as in Shade
        EXPECT_EQ(get_order(runtime), 65);
        EXPECT_EQ(find<int32_t(pair)>(runtime, "take_pair")(make(7)), 708);
        EXPECT_EQ(get_order(runtime), 87);
    });
}

TEST(owned_types, fixed_array_with_owners_in_it) {
    use([](runtime &runtime) {
        using grid = value<std::array<std::array<file, 2>, 2>>;
        { const auto files = find<grid()>(runtime, "make_grid")(); EXPECT_EQ((*files)[1][1].id, 4); }
        EXPECT_EQ(get_order(runtime), 4321);
        EXPECT_EQ(find<int32_t(grid)>(runtime, "take_grid")(find<grid()>(runtime, "make_grid")()), 3);
        EXPECT_EQ(get_order(runtime), 4321);

        using objects = value<std::array<owned_reference<file>, 2>>;
        { const auto files = find<objects()>(runtime, "make_objects")(); EXPECT_EQ((*files)[0]->id, 1); }
        EXPECT_EQ(get_order(runtime), 21);
        EXPECT_EQ(find<int32_t(objects)>(runtime, "take_objects")(find<objects()>(runtime, "make_objects")()), 2);
        EXPECT_EQ(get_order(runtime), 21);

        using rows = value<std::array<owned_array<file>, 2>>;
        { const auto files = find<rows()>(runtime, "make_rows")(); EXPECT_FALSE((*files)[1]); }
        EXPECT_EQ(get_order(runtime), 21);
        EXPECT_EQ(find<int32_t(rows)>(runtime, "take_rows")(find<rows()>(runtime, "make_rows")()), 2);
        EXPECT_EQ(get_order(runtime), 21);

        using folders = value<std::array<folder, 2>>;
        {
            auto values = find<folders()>(runtime, "make_folders")();
            EXPECT_EQ((*values)[0].others[1].id, 2);
            //something that is taken out of it has another owner
            const auto taken = std::move((*values)[0].others);
            (*values)[1].first = std::move((*values)[0].first);
            (*values)[1].first->id = 9;
        }
        //first `taken`, which is declared last
        EXPECT_EQ(get_order(runtime), 219);
        EXPECT_EQ(find<int32_t(int8_t, folders, int8_t)>(runtime, "take_folders")(1, find<folders()>(runtime, "make_folders")(), 2), 233);
        EXPECT_EQ(get_order(runtime), 212);
    });
}

TEST(owned_types, exit_in_the_middle_of_a_fixed_array) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);

    {
        const auto files = find<value<std::array<file, 2>>(int32_t)>(runtime, "make_pair")(98);
    }

    //the last element used `exit`, so the runtime error of the first one does not happen
    EXPECT_THROW(get_order(runtime), shade::program_exit);
    EXPECT_EQ(runtime.end(), 7);
}

TEST(owned_types, null_and_bounds) {
    const std::string null = "A value that is null is used.";
    const std::string bounds = "The index is out of bounds.";
    std::vector numbers = {1, 2, 3};
    const array<int32_t> filled(numbers.data(), numbers.size());

    EXPECT_EQ(filled[2], 3);
    EXPECT_EQ(get_error([&] { (void) filled[3]; }), bounds);
    EXPECT_EQ(get_error([] { (void) array<int32_t>()[0]; }), null);
    EXPECT_EQ(get_error([] { (void) array<int32_t>().get_length(); }), null);
    EXPECT_EQ(get_error([] { (void) owned_array<int32_t>()[0]; }), null);
    EXPECT_EQ(get_error([] { (void) owned_array<int32_t>().begin(); }), null);
    EXPECT_EQ(get_error([] { (void) *owned_reference<int32_t>(); }), null);
}

TEST(owned_types, array_of_the_host) {
    use([](const runtime &runtime) {
        std::vector numbers = {1, 2, 3};
        EXPECT_EQ(find<int32_t(array<const int32_t>)>(runtime, "sum")(array<int32_t>(numbers.data(), numbers.size())), 6);
    });
}

TEST(owned_types, exit_in_a_destructor) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);
    const auto make = find<owned_reference<file>(int32_t)>(runtime, "make_object");
    auto other = make(1);
    auto files = find<owned_array<file>(int32_t)>(runtime, "make_array")(2);
    make(99).reset();

    //from here on, nothing is released anymore, and each call throws the same
    other.reset();
    files.reset();
    EXPECT_THROW(get_order(runtime), shade::program_exit);
    EXPECT_THROW((void) runtime.create_object<file>(), shade::program_exit);
    EXPECT_THROW((void) runtime.create_array<int32_t>(1), shade::program_exit);
}

TEST(owned_types, runtime_error_in_a_destructor) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);

    {
        const auto value = find<shade::value<file>(int32_t)>(runtime, "make_value")(98);
    }

    EXPECT_EQ(get_error([&] { get_order(runtime); }), "An integer is divided by zero.");
    EXPECT_EQ(get_error([&] { (void) runtime.create_array<int32_t>(1); }), "An integer is divided by zero.");
}

TEST(owned_types, value_that_is_left_after_the_end) {
    std::optional<value<file>> left;

    {
        runtime runtime;
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source), "");
        ASSERT_EQ(runtime.run(), 0);
        left = find<value<file>(int32_t)>(runtime, "make_value")(99);
        const auto get = find<int64_t()>(runtime, "get_order");
        ASSERT_EQ(runtime.end(), 0);

        //the destructor would use `exit`, but does not run anymore
        left.reset();
        EXPECT_EQ(runtime.end(), 0);
        EXPECT_THROW(get(), std::logic_error);
        EXPECT_THROW((void) runtime.create_object<file>(), std::logic_error);
        EXPECT_THROW((void) runtime.create_array<int32_t>(1), std::logic_error);
    }
}

TEST(owned_types, only_a_debug_build_checks_the_thread) {
    for (const bool is_debug_build : {true, false}) {
        runtime runtime;
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source, is_debug_build), "");
        ASSERT_EQ(runtime.run(), 0);
        bool has_failed = false;

        std::thread([&] {
            try {
                (void) runtime.create_array<int32_t>(1);
            } catch (const std::logic_error &) {
                has_failed = true;
            }
        }).join();

        EXPECT_EQ(has_failed, is_debug_build);
    }
}

TEST(owned_types, result_of_a_host_function_that_has_been_moved) {
    //every parameter is released once, and the program gets an error at the call
    runtime runtime;
    add_types(runtime);
    runtime.add_function<+[](value<file> first, owned_reference<file>, value<file>) {
        const auto other = std::move(first);
        return first;
    }>("give");
    ASSERT_EQ(load_program(runtime, std::string(source) + "@external_host\nfunc give(file a, owned ref file b, file c) -> file;\n@preserve func call() { file f = give(make_value(1), make_object(2), make_value(3)); }\nfunc count() -> i64 { return order; }"), "");
    ASSERT_EQ(runtime.run(), 0);
    const auto usage = runtime.get_memory_usage();
    EXPECT_EQ(get_error([&] { find<void()>(runtime, "call")(); }), "A value that is null is used.");
    EXPECT_EQ(runtime.get_memory_usage().block_count, usage.block_count);
    EXPECT_FALSE(runtime.end().has_value());
}
