//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/program_exit.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::owned_array;
using shade::owned_reference;
using shade::runtime;
using shade::value;

namespace {
    struct file {
        int32_t id;
    };

    struct node {
        int32_t id;
        owned_reference<node> next;
    };

    /// The numbers of the destructors in Shade that have run.
    std::string released;

    void note(const int32_t id) {
        released += std::to_string(id) + " ";
    }

    //the number 99 ends the program, and 98 gives a runtime error on line 5
    constexpr std::string_view source = R"(@external_host
func note(i32 id);
func end_program(i32 id) {
    if (id == 99) { exit 7; }
    if (id == 98) { i32 zero = 0; id = 1 / zero; }
}
@preserve struct file { i32 id; constructor(i32 n) { id = n; } destructor() { note(id); end_program(id); } }
struct node { i32 id; owned ref node next; destructor() { note(id); end_program(id); } }
@preserve func make_array(i32 first) -> owned file[] { return { file(first), file(first + 1) }; }
@preserve func make_value(i32 id) -> file { return file(id); }
@preserve func make_chain(i32 a, i32 b, i32 c) -> owned ref node { return new { id = a, next := new { id = b, next := new { id = c, next := null } } }; }
func make_circle() {
    owned ref node a := new node { id = 1, next := null };
    a.next := new node { id = 2, next := null };
    ref node last := a.next;
    last.next <- a;
}
@preserve func call(i32 id) { end_program(id); }
)";

    constexpr std::string_view division_by_zero = "main.shade:5: An integer is divided by zero.";

    /// Loads and runs the source with some more statements, in a debug and a release build.
    void use(const std::string_view statements, const std::function<void(runtime &, const std::expected<int32_t, shade::runtime_error> &)> &function) {
        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            released.clear();
            runtime runtime;
            runtime.add_struct<file>("file").field<&file::id>("id");
            runtime.add_struct<node>("node").field<&node::id>("id").field<&node::next>("next");
            runtime.add_function<&note>("note");
            ASSERT_EQ(load_program(runtime, std::string(source) + std::string(statements), is_debug_build), "");
            const auto result = runtime.run();
            function(runtime, result);
        }
    }

    owned_array<file> make_array(const runtime &runtime, const int32_t first) {
        return runtime.find_function<owned_array<file>(int32_t)>("make_array").value()(first);
    }

    value<file> make_value(const runtime &runtime, const int32_t id) {
        return runtime.find_function<value<file>(int32_t)>("make_value").value()(id);
    }

    owned_reference<node> make_chain(const runtime &runtime, const int32_t first, const int32_t second, const int32_t third) {
        return runtime.find_function<owned_reference<node>(int32_t, int32_t, int32_t)>("make_chain").value()(first, second, third);
    }

    std::string describe(const std::expected<int32_t, shade::runtime_error> &result) {
        return result ? std::to_string(*result) : result.error().what();
    }

    /// A second call must give the same.
    void expect_end(runtime &runtime, const std::string_view description) {
        EXPECT_EQ(describe(runtime.end()), description);
        EXPECT_EQ(describe(runtime.end()), description);
    }
}

TEST(runtime_end, values_that_are_alive) {
    use("file variable = file(5);", [](runtime &runtime, const auto &) {
        auto object = runtime.create_object<file>(1);
        const auto other_object = runtime.create_object<file>(2);
        auto files = make_array(runtime, 3);
        const auto other_files = make_array(runtime, 3);
        std::vector<owned_reference<file>> elements;
        elements.push_back(runtime.create_object<file>(4));
        elements.push_back(nullptr);
        const auto objects = runtime.create_array(std::move(elements));
        const auto numbers = runtime.create_array<int32_t>(3);
        const auto chain = make_chain(runtime, 1, 2, 3);
        std::optional<value<file>> single = make_value(runtime, 6);
        const auto usage = runtime.get_memory_usage();
        EXPECT_EQ(usage.block_count, 10);

        expect_end(runtime, "0");
        EXPECT_EQ(released, "5 ");
        EXPECT_EQ(runtime.get_memory_usage(), usage);

        //the values themselves can still be used
        EXPECT_EQ(files[1].id, 4);
        EXPECT_EQ(objects[0]->id, 4);
        EXPECT_EQ(chain->next->next->id, 3);

        object.reset();
        files.reset();
        single.reset();
        objects[0].reset();
        EXPECT_FALSE(object);
        EXPECT_FALSE(files);
        EXPECT_FALSE(objects[0]);
        EXPECT_EQ(released, "5 ");
        EXPECT_EQ(runtime.get_memory_usage(), usage);
    });

    //nor did a destructor run after the function
    EXPECT_EQ(released, "5 ");
}

TEST(runtime_end, values_that_are_moved_afterwards) {
    use("", [](runtime &runtime, const auto &) {
        auto object = runtime.create_object<file>(1);
        auto other_object = runtime.create_object<file>(2);
        auto files = make_array(runtime, 3);
        auto other_files = make_array(runtime, 5);
        auto single = make_value(runtime, 7);
        auto other_single = make_value(runtime, 8);
        expect_end(runtime, "0");

        const auto moved_object = std::move(object);
        EXPECT_FALSE(object);
        EXPECT_EQ(moved_object->id, 1);
        //the old values have to be released here
        object = std::move(other_object);
        object = nullptr;
        files = std::move(other_files);
        EXPECT_EQ(files[0].id, 5);
        single = std::move(other_single);
        EXPECT_EQ(single->id, 8);
        const auto moved_single = std::move(single);
        EXPECT_EQ(moved_single->id, 8);
    });

    EXPECT_EQ(released, "");
}

TEST(runtime_end, origins_of_the_blocks_that_are_left) {
    use("make_circle();", [](runtime &runtime, const auto &) {
        const auto numbers = runtime.create_array<int64_t>(4);
        const auto origins = runtime.get_memory_origins();
        expect_end(runtime, "0");
        EXPECT_EQ(runtime.get_memory_origins(), origins);
        EXPECT_EQ(runtime.get_memory_usage().block_count, 3);
        EXPECT_EQ(released, "");
    });
}

TEST(runtime_end, exit_in_the_middle_of_a_release) {
    use("file variable = file(5);", [](runtime &runtime, const auto &) {
        auto object = runtime.create_object<file>(1);
        auto files = make_array(runtime, 3);
        make_chain(runtime, 10, 99, 12).reset();
        EXPECT_EQ(released, "10 99 ");
        //the first two of the chain are on the list of blocks that must be released
        EXPECT_EQ(runtime.get_memory_usage().block_count, 3);
        object.reset();
        expect_end(runtime, "7");
        EXPECT_EQ(runtime.get_memory_usage().block_count, 3);
        files.reset();
        const auto moved = std::move(files);
    });

    EXPECT_EQ(released, "10 99 ");
}

TEST(runtime_end, runtime_error_in_the_middle_of_an_array) {
    use("", [](runtime &runtime, const auto &) {
        const auto chain = make_chain(runtime, 1, 2, 3);
        //the last element comes first
        make_array(runtime, 97).reset();
        EXPECT_EQ(released, "98 ");
        expect_end(runtime, division_by_zero);
        EXPECT_EQ(chain->next->id, 2);
    });

    EXPECT_EQ(released, "98 ");
}

TEST(runtime_end, end_is_never_called) {
    //the destructor of the runtime does it
    use("make_circle(); file variable = file(5);", [](runtime &runtime, const auto &) {
        const auto object = runtime.create_object<file>(1);
    });
    EXPECT_EQ(released, "1 5 ");

    //the program ended in the middle of a release, so no other destructor runs
    use("file variable = file(5);", [](runtime &runtime, const auto &) {
        const auto files = make_array(runtime, 3);
        make_chain(runtime, 10, 98, 12).reset();
    });
    EXPECT_EQ(released, "10 98 ");
}

TEST(runtime_end, result_of_run) {
    use("exit 3;", [](runtime &runtime, const auto &result) {
        EXPECT_EQ(describe(result), "3");
        expect_end(runtime, "3");
    });
    use("exit 0;", [](runtime &runtime, const auto &) { expect_end(runtime, "0"); });
    use("call(98);", [](runtime &runtime, const auto &result) {
        EXPECT_EQ(describe(result), division_by_zero);
        expect_end(runtime, division_by_zero);
    });
}

TEST(runtime_end, result_of_a_call_of_the_host) {
    use("file variable = file(5);", [](runtime &runtime, const auto &result) {
        EXPECT_EQ(describe(result), "0");
        EXPECT_THROW(runtime.find_function<void(int32_t)>("call").value()(99), shade::program_exit);
        expect_end(runtime, "7");
    });
    use("file variable = file(5);", [](runtime &runtime, const auto &) {
        EXPECT_THROW(runtime.find_function<void(int32_t)>("call").value()(98), shade::runtime_error);
        expect_end(runtime, division_by_zero);
    });

    EXPECT_EQ(released, "");
}

TEST(runtime_end, result_of_a_release_by_the_host) {
    use("file variable = file(99);", [](runtime &runtime, const auto &) {
        runtime.create_object<file>(98).reset();
        expect_end(runtime, division_by_zero);
    });
    use("file variable = file(98);", [](runtime &runtime, const auto &) {
        (void) make_value(runtime, 99);
        expect_end(runtime, "7");
    });

    EXPECT_EQ(released, "99 ");
}

TEST(runtime_end, result_of_the_end_itself) {
    use("file first = file(1); file variable = file(99);", [](runtime &runtime, const auto &) {
        expect_end(runtime, "7");
        EXPECT_EQ(released, "99 ");
    });
    use("file first = file(1); file variable = file(98);", [](runtime &runtime, const auto &) {
        expect_end(runtime, division_by_zero);
        EXPECT_EQ(released, "98 ");
    });
}

TEST(runtime_end, program_that_did_not_run) {
    runtime empty;
    expect_end(empty, "0");

    runtime loaded;
    ASSERT_TRUE(loaded.load({}));
    expect_end(loaded, "0");
}

namespace {
    /// What was in use while each destructor ran.
    std::vector<shade::memory_usage> usages;

    void note_usage(const runtime &runtime, int32_t) {
        usages.push_back(runtime.get_memory_usage());
    }
}

TEST(runtime_end, blocks_in_use_while_an_array_is_released) {
    //the host and Shade release the same arrays: with structs, objects and arrays in them
    constexpr std::string_view statements = R"(@external_host
func note_usage(i32 id);
struct noted { i32 id; constructor(i32 n) { id = n; } destructor() { note_usage(id); } }
@preserve func make_values() -> owned noted[] { return { noted(1), noted(2) }; }
@preserve func make_objects() -> owned ref noted[] { return { new noted(1), null, new noted(2) }; }
@preserve func make_rows() -> owned noted[][] { return { make_values(), make_values() }; }
@preserve func release_values() { owned noted[] a <- make_values(); a := null; }
@preserve func release_objects() { owned ref noted[] a <- make_objects(); a := null; }
@preserve func release_rows() { owned noted[][] a <- make_rows(); a := null; }
)";

    struct noted {
        int32_t id;
    };

    const auto get_usages = [](const std::function<void()> &function) {
        usages.clear();
        function();

        return std::exchange(usages, {});
    };

    for (const bool is_debug_build : {true, false}) {
        runtime runtime;
        runtime.add_struct<noted>("noted").field<&noted::id>("id");
        runtime.add_function<+[](shade::runtime &owner, const int32_t id) { note_usage(owner, id); }>("note_usage");
        ASSERT_EQ(load_program(runtime, statements, is_debug_build), "");
        ASSERT_EQ(runtime.run(), 0);

        const auto compare = [&](const auto &make, const std::string_view release, const std::vector<size_t> &block_counts) {
            SCOPED_TRACE(release);
            const auto of_shade = get_usages(runtime.find_function<void()>(release).value());
            const auto of_host = get_usages([&] { (void) make(); });
            std::vector<size_t> counts;

            for (const auto &usage : of_host) {
                counts.push_back(usage.block_count);
            }

            EXPECT_EQ(of_host, of_shade);
            EXPECT_EQ(counts, block_counts);
            EXPECT_EQ(runtime.get_memory_usage().block_count, 0);
        };

        compare(runtime.find_function<owned_array<noted>()>("make_values").value(), "release_values", {0, 0});
        compare(runtime.find_function<owned_array<owned_reference<noted>>()>("make_objects").value(), "release_objects", {1, 0});
        compare(runtime.find_function<owned_array<owned_array<noted>>()>("make_rows").value(), "release_rows", {1, 1, 0, 0});
    }
}

TEST(runtime_end, exit_in_the_middle_of_an_array_of_objects) {
    use("@preserve func make_objects() -> owned ref file[] { return { new file(1), new file(99), new file(3) }; }", [](runtime &runtime, const auto &) {
        runtime.find_function<owned_array<owned_reference<file>>()>("make_objects").value()().reset();
        EXPECT_EQ(released, "3 99 ");
        //the array and the object with the number 99 are on the list of blocks that must be released
        EXPECT_EQ(runtime.get_memory_usage().block_count, 1);
        expect_end(runtime, "7");
    });
    EXPECT_EQ(released, "3 99 ");
}
