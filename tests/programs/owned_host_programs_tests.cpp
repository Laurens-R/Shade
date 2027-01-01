//
// Created by Laurens Ruijtenberg on 24/12/2026.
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
#include <runtime/owned_reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/value.hpp>

#include "compiled_source.hpp"

using shade::array;
using shade::owned_array;
using shade::owned_reference;
using shade::runtime;
using shade::value;

namespace {
    struct file {
        int32_t id;
    };

    /// What the host keeps between two calls. Each test starts and ends without a value.
    owned_reference<file> kept;

    void keep(owned_reference<file> object) {
        kept = std::move(object);
    }

    void release_kept() {
        kept.reset();
    }

    owned_reference<file> give_back(owned_reference<file> object) {
        return object;
    }

    void ignore(owned_reference<file>, owned_array<file>, value<file>) {
    }

    owned_reference<file> create(runtime &owner, const int32_t id) {
        return owner.create_object<file>(id);
    }

    owned_array<owned_reference<file>> create_files(runtime &owner, const int32_t count) {
        std::vector<owned_reference<file>> files;

        for (int32_t index = 1; index <= count; ++index) {
            files.push_back(owner.create_object<file>(index));
        }

        return owner.create_array(std::move(files));
    }

    owned_array<int32_t> create_numbers(runtime &owner, const int32_t count) {
        return owner.create_array<int32_t>(static_cast<size_t>(count));
    }

    value<file> change(value<file> object) {
        object->id++;
        return object;
    }

    value<file> create_value(runtime &owner, const int32_t id) {
        return owner.create_value<file>(id);
    }

    value<std::array<file, 2>> change_both(value<std::array<file, 2>> files) {
        for (auto &object : *files) {
            object.id++;
        }

        return files;
    }

    value<std::array<file, 2>> create_both(runtime &owner, const int32_t id) {
        return owner.create_value<std::array<file, 2>>(std::array{owner.create_value<file>(id), owner.create_value<file>(id + 1)});
    }

    value<std::array<std::array<file, 2>, 2>> create_nested(runtime &owner, value<std::array<file, 2>> last) {
        return owner.create_value<std::array<std::array<file, 2>, 2>>(std::array{create_both(owner, 1), std::move(last)});
    }

    /// The element with this index has been moved already.
    value<std::array<file, 2>> create_from_moved(runtime &owner, const int32_t moved_index) {
        std::array files = {owner.create_value<file>(1), owner.create_value<file>(2)};
        const auto moved = std::move(files[static_cast<size_t>(moved_index)]);

        return owner.create_value<std::array<file, 2>>(std::move(files));
    }

    void ignore_both(value<std::array<file, 2>>, int32_t) {
    }

    value<std::array<owned_reference<file>, 2>> create_objects(runtime &owner, value<std::array<owned_reference<file>, 2>> old) {
        auto objects = owner.create_value<std::array<owned_reference<file>, 2>>();
        (*objects)[0] = std::move((*old)[1]);
        (*objects)[1] = owner.create_object<file>(5);

        return objects;
    }

    int32_t sum(const array<const int32_t> numbers) {
        if (!numbers) {
            return -1;
        }

        int32_t result = 0;

        for (const auto number : numbers) {
            result += number;
        }

        return result;
    }

    void fail(owned_reference<file>, value<file>) {
        throw std::invalid_argument("The host does not want this.");
    }

    //the destructor appends the number to `order`, and the number 99 ends the program
    constexpr std::string_view declarations = R"(
i64 order = 0;
@preserve struct file {
    i32 id;
    constructor(i32 number) { id = number; }
    destructor() {
        if (id == 99) { exit 7; }
        if (id == 98) { i32 zero = 0; id = 1 / zero; }
        order = order * 10 + i64(id);
    }
}
@external_host
func keep(owned ref file object);
@external_host
func release_kept();
@external_host
func give_back(owned ref file object) -> owned ref file;
@external_host
func ignore(owned ref file a, owned file[] b, file c);
@external_host
func create(i32 id) -> owned ref file;
@external_host
func create_files(i32 count) -> owned ref file[];
@external_host
func create_numbers(i32 count) -> owned i32[];
@external_host
func change(file object) -> file;
@external_host
func create_value(i32 id) -> file;
@external_host
func change_both(file[2] files) -> file[2];
@external_host
func create_both(i32 id) -> file[2];
@external_host
func create_nested(file[2] last) -> file[2][2];
@external_host
func create_from_moved(i32 moved_index) -> file[2];
@external_host
func ignore_both(file[2] files, i32 other);
@external_host
func create_objects(owned ref file[2] old) -> owned ref file[2];
@external_host
func sum(const i32[] numbers) -> i32;
@external_host
func fail(owned ref file a, file b);
)";

    /// Describes how the program ended, and whether blocks are left if it finished.
    std::string describe_run(const std::string_view code, const bool is_debug_build) {
        runtime runtime;
        runtime.add_struct<file>("file").field<&file::id>("id");
        runtime.add_function<&keep>("keep");
        runtime.add_function<&release_kept>("release_kept");
        runtime.add_function<&give_back>("give_back");
        runtime.add_function<&ignore>("ignore");
        runtime.add_function<&create>("create");
        runtime.add_function<&create_files>("create_files");
        runtime.add_function<&create_numbers>("create_numbers");
        runtime.add_function<&change>("change");
        runtime.add_function<&create_value>("create_value");
        runtime.add_function<&change_both>("change_both");
        runtime.add_function<&create_both>("create_both");
        runtime.add_function<&create_nested>("create_nested");
        runtime.add_function<&create_from_moved>("create_from_moved");
        runtime.add_function<&ignore_both>("ignore_both");
        runtime.add_function<&create_objects>("create_objects");
        runtime.add_function<&sum>("sum");
        runtime.add_function<&fail>("fail");

        if (const auto loaded = runtime.load(compile_source(std::string(declarations) + std::string(code), is_debug_build)); !loaded) {
            return "load error: " + loaded.error().front().text;
        }

        const auto result = runtime.run();

        //after an error, this does nothing
        kept.reset();

        if (!result) {
            return result.error().get_text();
        }

        //the program has no variables with blocks
        return "exit code " + std::to_string(*result) + ", blocks " + std::to_string(*result == 0 ? runtime.get_memory_usage().block_count : 0);
    }

    /// Runs the statements in a function `test`, which returns a number that must be 0.
    void expect_finished(const std::string_view statements) {
        const auto code = "\nfunc test() -> i32 {\n" + std::string(statements) + "\n}\nfunc main() { i32 result = test(); if (result != 0) { exit result; } }";
        SCOPED_TRACE(statements);
        EXPECT_EQ(describe_run(code, true), "exit code 0, blocks 0") << "in a debug build";
        EXPECT_EQ(describe_run(code, false), "exit code 0, blocks 0") << "in a release build";
    }

    void expect_end(const std::string_view code, const std::string_view description) {
        SCOPED_TRACE(code);
        EXPECT_EQ(describe_run(code, true), description) << "in a debug build";
        EXPECT_EQ(describe_run(code, false), description) << "in a release build";
    }
}

TEST(owned_host_programs, host_keeps_an_object) {
    expect_finished("keep(new file(1)); if (order != 0) { return 1; } keep(new file(2)); if (order != 1) { return 2; } release_kept(); return order == 12 ? 0 : 3;");
}

TEST(owned_host_programs, host_returns_what_it_received) {
    expect_finished("{ owned ref file a := new file(1); ref file b := a; a <- give_back(<- a); if (a !== b || order != 0) { return 1; } } if (order != 1) { return 2; } return give_back(null) :== null ? 0 : 3;");
}

TEST(owned_host_programs, host_releases_its_parameters) {
    expect_finished("owned file[] files := { file(2), file(3) }; ignore(new file(1), <- files, file(4)); return order == 1324 || order == 4321 ? 0 : i32(order);");
}

TEST(owned_host_programs, host_creates_values) {
    expect_finished("{ owned ref file a <- create(5); if (a.id != 5) { return 1; } } if (order != 5) { return 2; } create(6); return order == 56 ? 0 : 3;");
    expect_finished("{ owned ref file[] files <- create_files(3); if (lengthof(files) != 3 || files[2].id != 3) { return 1; } } return order == 321 ? 0 : 2;");
    expect_finished("owned i32[] numbers <- create_numbers(4); numbers[3] = 5; return lengthof(numbers) == 4 && sum(numbers) == 5 ? 0 : 1;");
}

TEST(owned_host_programs, value_with_a_destructor) {
    expect_finished("{ file a = change(file(1)); if (a.id != 2 || order != 0) { return 1; } a = change(file(3)); if (order != 2) { return 2; } } return order == 24 ? 0 : 3;");
}

TEST(owned_host_programs, host_creates_a_value) {
    expect_finished("{ file a = create_value(5); if (a.id != 5 || order != 0) { return 1; } a = create_value(6); if (order != 5) { return 2; } } if (order != 56) { return 3; } create_value(7); return order == 567 ? 0 : 4;");
}

TEST(owned_host_programs, fixed_array_with_a_destructor) {
    expect_finished("{ file[2] a = change_both({ file(1), file(2) }); if (a[0].id != 2 || a[1].id != 3 || order != 0) { return 1; } a = change_both({ file(4), file(5) }); if (order != 32) { return 2; } } return order == 3265 ? 0 : 3;");
    expect_finished("ignore_both({ file(1), file(2) }, 3); return order == 21 ? 0 : 1;");
    expect_finished("{ owned ref file[2] a <- create_objects({ new file(1), new file(2) }); if (order != 1 || a[0].id != 2 || a[1].id != 5) { return 1; } } return order == 152 ? 0 : 2;");
}

TEST(owned_host_programs, host_creates_a_fixed_array_with_elements) {
    expect_finished("{ file[2] a = create_both(5); if (a[0].id != 5 || a[1].id != 6 || order != 0) { return 1; } a = create_both(7); if (order != 65) { return 2; } } if (order != 6587) { return 3; } create_both(1); return order == 658721 ? 0 : 4;");
    expect_finished("{ file[2][2] a = create_nested(create_both(3)); if (a[0][0].id != 1 || a[0][1].id != 2 || a[1][0].id != 3 || a[1][1].id != 4 || order != 0) { return 1; } } return order == 4321 ? 0 : 2;");
    expect_end("create_from_moved(0); exit 1;", "A value that is null is used.");
    expect_end("create_from_moved(1); exit 1;", "A value that is null is used.");
    expect_end("create_both(98); exit 1;", "exit code 7, blocks 0");
}

TEST(owned_host_programs, arrays) {
    expect_finished("i32[3] a = { 1, 2, 3 }; i32[] none := null; return sum(a) == 6 && sum(none) == -1 && sum(null) == -1 && sum({ 4, 5 }) == 9 ? 0 : 1;");
}

TEST(owned_host_programs, destructor_that_ends_the_program) {
    expect_end("keep(new file(99)); release_kept(); exit 1;", "exit code 7, blocks 0");
    expect_end("keep(new file(98)); release_kept(); exit 1;", "An integer is divided by zero.");
    expect_end("change(file(98)); exit 1;", "exit code 7, blocks 0");
    expect_end("ignore_both({ file(98), file(99) }, 1); exit 1;", "exit code 7, blocks 0");
    expect_end("ignore_both({ file(99), file(98) }, 1); exit 1;", "An integer is divided by zero.");
    //the first one ends the program, so the other destructors do not run
    expect_end("ignore(new file(99), null, file(99)); exit 1;", "exit code 7, blocks 0");
}

TEST(owned_host_programs, exception_while_owned_arguments_are_alive) {
    expect_end("fail(new file(1), file(2)); exit 1;", "The host does not want this.");
    //a destructor that ends the program comes before the exception
    expect_end("fail(new file(99), file(2)); exit 1;", "exit code 7, blocks 0");
}
