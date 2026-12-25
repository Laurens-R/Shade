//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/host/host_function_object.hpp>
#include <runtime/host/host_function_object_list.hpp>

using shade::host_function_object;
using shade::host_function_object_list;

namespace {
    /// An object with a callable of C++ after it, as in a block.
    struct tested_object {
        host_function_object object;
        std::function<void()> *on_destroy;
    };

    /// A list with objects that write down their number when they are destroyed.
    struct tested_list {
        host_function_object_list list;
        std::array<std::function<void()>, 4> functions;
        std::array<tested_object, 4> objects{};
        std::vector<size_t> destroyed;

        tested_list() {
            for (size_t index = 0; index < objects.size(); ++index) {
                functions[index] = [this, index] { destroyed.push_back(index); };
                objects[index].on_destroy = &functions[index];
                objects[index].object.destroy = [](void *const callable) { (**static_cast<std::function<void()> **>(callable))(); };
                list.add(objects[index].object);
            }
        }

        host_function_object &get(const size_t index) {
            return objects[index].object;
        }
    };

    using numbers = std::vector<size_t>;
}

TEST(host_function_object_list, callable_is_directly_after_the_object) {
    tested_object object{};
    EXPECT_EQ(object.object.get_callable(), &object.on_destroy);
}

TEST(host_function_object_list, destroys_everything_once) {
    tested_list test;
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed, (numbers{3, 2, 1, 0}));
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed.size(), 4);
}

TEST(host_function_object_list, remove) {
    //the last, first and only one
    for (const size_t removed : {0, 1, 2, 3}) {
        SCOPED_TRACE(removed);
        tested_list test;
        test.list.remove(test.get(removed));
        numbers expected = {3, 2, 1, 0};
        std::erase(expected, removed);
        test.list.destroy_all();
        EXPECT_EQ(test.destroyed, expected);
    }

    tested_list test;

    for (const size_t removed : {1, 3, 0, 2}) {
        test.list.remove(test.get(removed));
    }

    test.list.destroy_all();
    EXPECT_TRUE(test.destroyed.empty());
    test.list.add(test.get(2));
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed, numbers{2});
}

TEST(host_function_object_list, destroy) {
    tested_list test;
    test.list.destroy(test.get(1));
    EXPECT_EQ(test.destroyed, numbers{1});
    test.functions[2] = [] { throw std::runtime_error("The destructor failed."); };
    EXPECT_THROW(test.list.destroy(test.get(2)), std::runtime_error);
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed, (numbers{1, 3, 0}));
}

TEST(host_function_object_list, list_changes_during_destroy_all) {
    tested_list test;
    test.list.remove(test.get(0));
    //the next one is destroyed by this one, and another one is new
    test.functions[3] = [&test] {
        test.destroyed.push_back(3);
        test.list.destroy(test.get(2));
        test.list.add(test.get(0));
    };
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed, (numbers{3, 2, 0, 1}));
}

TEST(host_function_object_list, exception_does_not_stop_the_others) {
    tested_list test;
    test.functions[3] = [] { throw std::runtime_error("The destructor failed."); };
    test.functions[1] = [] { throw 5; };
    test.list.destroy_all();
    EXPECT_EQ(test.destroyed, (numbers{2, 0}));
}
