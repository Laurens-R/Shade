//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

#include <gtest/gtest.h>

#include <runtime/owned_function.hpp>
#include <runtime/runtime.hpp>

#include "loaded_program.hpp"

using shade::owned_function;
using shade::runtime;

namespace {
    /// What has happened, in order.
    std::string events;

    void note(const std::string_view event) {
        events += std::string(event) + " ";
    }

    struct counter {
        int32_t value = 0;
    };

    /// Tells when it is made and destroyed.
    template <char name>
    struct noted {
        explicit noted() {
            note(std::string("+") + name);
        }

        noted(const noted &) = delete;
        noted &operator=(const noted &) = delete;

        ~noted() {
            note(std::string("-") + name);
        }
    };

    int32_t count(runtime &runtime) {
        return ++runtime.get_host_data<counter>().value;
    }

    void note_from_shade(runtime &runtime, const int32_t id) {
        (void) runtime.get_host_data<noted<'a'>>();
        note(std::to_string(id));
    }

    constexpr std::string_view source = R"(@external_host
func note(i32 id);
struct file { i32 id; constructor(i32 n) { id = n; } destructor() { note(id); } }
file variable = file(1);
)";

    /// Runs the source with some more statements, and destroys the runtime. Returns what has happened.
    std::string run(const std::string_view statements, const bool is_debug_build) {
        events.clear();

        {
            runtime runtime;
            runtime.add_function<&note_from_shade>("note");
            EXPECT_EQ(load_program(runtime, std::string(source) + std::string(statements), is_debug_build), "");
            (void) runtime.run();
            note("ran");
        }

        return events;
    }
}

TEST(host_data, same_object_for_each_call) {
    use_program("@external_host\nfunc count() -> i32;\n@preserve func twice() -> i32 { count(); return count(); }", [](runtime &runtime) {
        runtime.add_function<&count>("count");
        //also before the program is loaded
        runtime.get_host_data<counter>().value = 10;
    }, [](runtime &runtime) {
        EXPECT_EQ(runtime.find_function<int32_t()>("twice").value()(), 12);
        EXPECT_EQ(runtime.get_host_data<counter>().value, 12);
    });
}

TEST(host_data, each_runtime_has_its_own) {
    runtime first;
    runtime second;
    first.get_host_data<counter>().value = 1;
    EXPECT_EQ(second.get_host_data<counter>().value, 0);
    EXPECT_EQ(first.get_host_data<counter>().value, 1);
}

TEST(host_data, object_never_moves) {
    runtime runtime;
    const auto *const address = &runtime.get_host_data<counter>();
    (void) runtime.get_host_data<std::array<int32_t, 1>>();
    (void) runtime.get_host_data<std::array<int32_t, 2>>();
    (void) runtime.get_host_data<std::array<int32_t, 3>>();
    (void) runtime.get_host_data<std::array<int32_t, 4>>();
    (void) runtime.get_host_data<std::array<int32_t, 5>>();
    EXPECT_EQ(&runtime.get_host_data<counter>(), address);
}

TEST(host_data, destroyed_in_reverse_order) {
    events.clear();

    {
        runtime runtime;
        (void) runtime.get_host_data<noted<'a'>>();
        (void) runtime.get_host_data<noted<'b'>>();
        (void) runtime.get_host_data<noted<'a'>>();
        (void) runtime.get_host_data<noted<'c'>>();
    }

    EXPECT_EQ(events, "+a +b +c -c -b -a ");
}

TEST(host_data, destroyed_after_the_destructors_of_the_program) {
    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
        EXPECT_EQ(run("", is_debug_build), "ran +a 1 -a ");
        EXPECT_EQ(run("note(2);", is_debug_build), "+a 2 ran 1 -a ");
        //no destructor of Shade runs here
        EXPECT_EQ(run("note(2); exit 3;", is_debug_build), "+a 2 ran -a ");
        EXPECT_EQ(run("note(2); i32 zero = 0; note(1 / zero);", is_debug_build), "+a 2 ran -a ");
    }
}

TEST(host_data, stays_after_end) {
    events.clear();

    {
        runtime runtime;
        ASSERT_EQ(load_program(runtime, ""), "");
        ASSERT_TRUE(runtime.run());
        (void) runtime.get_host_data<noted<'a'>>();
        ASSERT_TRUE(runtime.end());
        (void) runtime.get_host_data<noted<'a'>>();
        note("ended");
    }

    EXPECT_EQ(events, "+a ended -a ");
}

TEST(host_data, destroyed_after_the_functions_of_the_host) {
    /// Uses the data while it is destroyed itself.
    struct user {
        runtime *owner;

        ~user() {
            (void) owner->get_host_data<noted<'a'>>();
            note("callable");
        }
    };

    events.clear();

    {
        runtime runtime;
        //the program ends without releasing the variable
        runtime.add_function<+[](shade::runtime &owner) {
            return owner.create_function<void()>([data = std::make_unique<user>(&owner)] { });
        }>("make");
        ASSERT_EQ(load_program(runtime, "@external_host\nfunc make() -> owned ref func();\nowned ref func() callback <- make();\nexit 1;"), "");
        ASSERT_EQ(runtime.run(), 1);
    }

    EXPECT_EQ(events, "+a callable -a ");
}

TEST(host_data, other_thread) {
    runtime runtime;
    ASSERT_EQ(load_program(runtime, "", true), "");
    bool has_failed = false;

    std::thread([&] {
        try {
            (void) runtime.get_host_data<counter>();
        } catch (const std::logic_error &) {
            has_failed = true;
        }
    }).join();

    EXPECT_TRUE(has_failed);
}
