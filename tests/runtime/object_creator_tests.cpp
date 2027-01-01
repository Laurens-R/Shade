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

#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/program_exit.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::owned_array;
using shade::owned_reference;
using shade::runtime;
using shade::value;

namespace {
    enum class color : uint8_t { red = 7, green };

    struct point {
        int32_t x;
        int32_t y;
        color kind;
    };

    struct node {
        int64_t value;
        owned_reference<node> next;
    };

    struct failing {
        owned_reference<node> n;
    };

    struct empty {
    };

    struct unregistered {
    };

    struct unregistered_number {
        int32_t number;
    };

    struct number {
        int32_t value;
    };

    struct part {
        int32_t id;
        color kind;
    };

    //`node` counts the ones that exist, and has no zero value. The number 99 for a `failing` ends the program.
    constexpr std::string_view source = R"(
i32 count = 0;
enum u8 color { red = 7, green }
@preserve struct point { i32 x; i32 y = 5; color kind; }
@preserve struct empty { }
@preserve struct node {
    i64 value;
    owned ref node next;
    constructor(i64 v) { value = v; count++; }
    constructor(i32 v, owned ref node n) { value = i64(v) * 10; next <- n; count++; }
    destructor() { count--; }
}
@preserve struct part { i32 id = 4; color kind; destructor() { count += id; } }
@preserve struct failing { owned ref node n; constructor(i32 id) { n := new node(1); if (id == 99) { exit 7; } } destructor() { count = 1000; } }
@preserve func take(node n) -> i64 { return n.value; }
@preserve func take_parts(part[2] parts) -> i32 { return parts[0].id * 10 + parts[1].id; }
@preserve func get_count() -> i32 { return count; }
)";

    void add_types(runtime &runtime) {
        runtime.add_enum<color>("color");
        runtime.add_struct<point>("point").field<&point::x>("x").field<&point::y>("y").field<&point::kind>("kind");
        runtime.add_struct<node>("node").field<&node::value>("value").field<&node::next>("next");
        runtime.add_struct<empty>("empty");
        runtime.add_struct<part>("part").field<&part::id>("id").field<&part::kind>("kind");
        runtime.add_struct<failing>("failing").field<&failing::n>("n");
    }

    void use(const std::function<void(runtime &)> &function) {
        use_program(source, &add_types, function);
    }

    int32_t get_count(const runtime &runtime) {
        return runtime.find_function<int32_t()>("get_count").value()();
    }

    std::string get_logic_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const std::logic_error &error) {
            return error.what();
        }

        return "no error";
    }
}

TEST(object_creator, struct_without_a_constructor) {
    use([](runtime &runtime) {
        const auto zero = runtime.create_object<point>();
        EXPECT_EQ(zero->x, 0);
        EXPECT_EQ(zero->y, 5);
        EXPECT_EQ(zero->kind, color::red);
        const auto filled = runtime.create_object<point>(point{.x = 1, .y = 2, .kind = color::green});
        EXPECT_EQ(filled->y, 2);
        EXPECT_EQ(filled->kind, color::green);
        EXPECT_TRUE(runtime.create_object<empty>());
        EXPECT_TRUE(runtime.create_object<empty>(empty()));
    });
}

TEST(object_creator, constructors) {
    use([](runtime &runtime) {
        {
            auto first = runtime.create_object<node>(int64_t{3});
            EXPECT_EQ(first->value, 3);
            EXPECT_FALSE(first->next);
            const auto second = runtime.create_object<node>(4, std::move(first));
            EXPECT_EQ(second->value, 40);
            EXPECT_EQ(second->next->value, 3);
            EXPECT_EQ(get_count(runtime), 2);
        }

        EXPECT_EQ(get_count(runtime), 0);
    });
}

TEST(object_creator, constructors_that_are_the_same_for_the_host) {
    constexpr std::string_view numbers = R"(
@preserve struct number {
    i32 value;
    constructor(i32 v) { value = v; }
    constructor(const i32 v) { value = v + 1; }
    constructor(i64 v) { value = 3; }
}
)";

    use_program(numbers, [](runtime &runtime) { runtime.add_struct<number>("number").field<&number::value>("value"); }, [](runtime &runtime) {
        const std::string text = "runtime: the struct `number` has more than one constructor with these parameters. They only differ in a `const` that C++ does not have.";
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<number>(5); }), text);
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<number>(5); }), text);
        EXPECT_EQ(runtime.create_object<number>(int64_t{5})->value, 3);
    });
}

TEST(object_creator, wrong_use) {
    use([](runtime &runtime) {
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<node>(); }), "runtime: the struct `node` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<node>(5); }), "runtime: the struct `node` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_object<point>(5); }), "runtime: the struct `point` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<node>(2); }), "runtime: the struct `node` has no zero value.");
        EXPECT_NE(get_logic_error([&] { (void) runtime.create_object<unregistered>(); }).find("is not registered"), std::string::npos);
    });

    runtime runtime;
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<int32_t>(2); }), "runtime: this needs a program that has been loaded.");
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_array<int32_t>(2); }), "runtime: a function of the program can only be called after `run` has started.");
}

TEST(object_creator, arrays_with_zero_values) {
    use([](runtime &runtime) {
        const auto numbers = runtime.create_array<double>(3);
        ASSERT_EQ(numbers.get_length(), 3);
        EXPECT_EQ(numbers[2], 0.0);
        EXPECT_EQ(runtime.create_array<color>(2)[1], color::red);
        EXPECT_EQ(runtime.create_array<point>(2)[1].y, 5);
        EXPECT_EQ((runtime.create_array<std::array<point, 2>>(2)[1][1].y), 5);
        EXPECT_FALSE(runtime.create_array<owned_reference<node>>(2)[1]);
        const auto none = runtime.create_array<int32_t>(0);
        EXPECT_TRUE(none);
        EXPECT_EQ(none.get_length(), 0);
    });
}

TEST(object_creator, arrays_with_elements) {
    use([](runtime &runtime) {
        EXPECT_EQ(runtime.create_array(std::vector{1, 2, 3})[2], 3);

        {
            std::vector<owned_reference<node>> nodes;
            nodes.push_back(runtime.create_object<node>(int64_t{1}));
            nodes.push_back(nullptr);
            nodes.push_back(runtime.create_object<node>(int64_t{2}));
            const auto array = runtime.create_array(std::move(nodes));
            EXPECT_EQ(array[2]->value, 2);
            EXPECT_EQ(get_count(runtime), 2);
        }

        EXPECT_EQ(get_count(runtime), 0);
        std::vector<owned_array<int32_t>> rows;
        rows.push_back(runtime.create_array<int32_t>(2));
        EXPECT_EQ(runtime.create_array(std::move(rows))[0].get_length(), 2);
    });
}

TEST(object_creator, no_memory_left) {
    use([](runtime &runtime) {
        auto other = runtime.create_object<node>(int64_t{1});
        runtime.set_memory_limit(runtime.get_memory_usage().bytes);
        EXPECT_FALSE(runtime.create_object<point>());
        EXPECT_FALSE(runtime.create_object<point>(point()));
        EXPECT_EQ(get_count(runtime), 1);
        //the argument is still released
        EXPECT_FALSE(runtime.create_object<node>(5, std::move(other)));
        EXPECT_EQ(get_count(runtime), 0);

        const auto create = [&](const auto &function) {
            try {
                function();
            } catch (const shade::runtime_error &error) {
                return std::string(error.what());
            }

            return std::string("no error");
        };

        EXPECT_EQ(create([&] { (void) runtime.create_array<int64_t>(1000); }), "There is no memory left.");
        EXPECT_EQ(create([&] { (void) runtime.create_array<int64_t>(SIZE_MAX); }), "There is no memory left.");
        EXPECT_EQ(create([&] { (void) runtime.create_array(std::vector<int64_t>(1000)); }), "There is no memory left.");
    });
}

TEST(object_creator, values) {
    use([](runtime &runtime) {
        {
            const auto usage = runtime.get_memory_usage();
            auto first = runtime.create_value<node>(int64_t{3});
            EXPECT_EQ(first->value, 3);
            EXPECT_FALSE(first->next);
            //a value has no block
            EXPECT_EQ(runtime.get_memory_usage(), usage);
            auto second = runtime.create_value<node>(4, runtime.create_object<node>(int64_t{5}));
            EXPECT_EQ(second->value, 40);
            EXPECT_EQ(second->next->value, 5);
            EXPECT_EQ(get_count(runtime), 3);
            first = std::move(second);
            EXPECT_EQ(get_count(runtime), 2);
            EXPECT_EQ(runtime.find_function<int64_t(value<node>)>("take").value()(std::move(first)), 40);
            EXPECT_EQ(get_count(runtime), 0);
        }

        EXPECT_EQ(get_count(runtime), 0);

        {
            const auto zero = runtime.create_value<part>();
            EXPECT_EQ(zero->id, 4);
            EXPECT_EQ(zero->kind, color::red);
            EXPECT_EQ(runtime.create_value<part>(part{.id = 10, .kind = color::green})->id, 10);
            EXPECT_EQ(get_count(runtime), 10);
        }

        EXPECT_EQ(get_count(runtime), 14);
        EXPECT_EQ(runtime.create_value<point>()->y, 5);
        (void) runtime.create_value<empty>();
    });
}

TEST(object_creator, values_of_fixed_arrays) {
    use([](runtime &runtime) {
        {
            auto parts = runtime.create_value<std::array<part, 2>>();
            EXPECT_EQ((*parts)[0].id, 4);
            EXPECT_EQ((*parts)[1].kind, color::red);
            (*parts)[1].id = 5;
            EXPECT_EQ((runtime.find_function<int32_t(value<std::array<part, 2>>)>("take_parts").value()(std::move(parts))), 45);
            EXPECT_EQ(get_count(runtime), 9);
        }

        EXPECT_EQ(get_count(runtime), 9);

        {
            const auto parts = runtime.create_value<std::array<std::array<part, 2>, 3>>();
            EXPECT_EQ((*parts)[2][1].id, 4);
        }

        EXPECT_EQ(get_count(runtime), 33);

        {
            auto nodes = runtime.create_value<std::array<owned_reference<node>, 2>>();
            EXPECT_FALSE((*nodes)[1]);
            (*nodes)[1] = runtime.create_object<node>(int64_t{1});
            EXPECT_EQ(get_count(runtime), 34);
        }

        EXPECT_EQ(get_count(runtime), 33);
    });
}

TEST(object_creator, fixed_array_with_elements) {
    use([](runtime &runtime) {
        {
            const auto usage = runtime.get_memory_usage();
            std::array elements = {runtime.create_value<node>(int64_t{1}), runtime.create_value<node>(int64_t{2})};
            const auto nodes = runtime.create_value<std::array<node, 2>>(std::move(elements));
            EXPECT_EQ((*nodes)[0].value, 1);
            EXPECT_EQ((*nodes)[1].value, 2);
            EXPECT_THROW((void) *elements[0], shade::runtime_error);
            EXPECT_THROW((void) *elements[1], shade::runtime_error);
            EXPECT_EQ(get_count(runtime), 2);
            //the array has no block
            EXPECT_EQ(runtime.get_memory_usage(), usage);
        }

        EXPECT_EQ(get_count(runtime), 0);

        {
            const auto nodes = runtime.create_value<std::array<node, 2>>(std::array{runtime.create_value<node>(int64_t{1}), runtime.create_value<node>(2, runtime.create_object<node>(int64_t{3}))});
            EXPECT_EQ((*nodes)[1].next->value, 3);
            EXPECT_EQ(get_count(runtime), 3);
        }

        EXPECT_EQ(get_count(runtime), 0);
    });
}

TEST(object_creator, nested_fixed_array_with_elements) {
    use([](runtime &runtime) {
        const auto create_row = [&](const int64_t number) {
            return runtime.create_value<std::array<node, 2>>(std::array{runtime.create_value<node>(number), runtime.create_value<node>(number + 1)});
        };

        {
            const auto rows = runtime.create_value<std::array<std::array<node, 2>, 3>>(std::array{create_row(1), create_row(3), create_row(5)});

            for (size_t index = 0; index < 6; ++index) {
                EXPECT_EQ((*rows)[index / 2][index % 2].value, static_cast<int64_t>(index) + 1);
            }

            EXPECT_EQ(get_count(runtime), 6);
        }

        EXPECT_EQ(get_count(runtime), 0);
    });
}

TEST(object_creator, fixed_array_with_elements_that_have_a_zero_value) {
    use([](runtime &runtime) {
        {
            const auto parts = runtime.create_value<std::array<part, 2>>(std::array{runtime.create_value<part>(), runtime.create_value<part>(part{.id = 10, .kind = color::green})});
            EXPECT_EQ((*parts)[0].id, 4);
            EXPECT_EQ((*parts)[1].id, 10);
            EXPECT_EQ((*parts)[1].kind, color::green);
        }

        EXPECT_EQ(get_count(runtime), 14);
        //a struct that needs no release
        EXPECT_EQ((*runtime.create_value<std::array<point, 1>>(std::array{runtime.create_value<point>()}))[0].y, 5);
    });
}

TEST(object_creator, fixed_array_with_an_element_that_has_been_moved) {
    use([](runtime &runtime) {
        for (size_t moved_index = 0; moved_index < 3; ++moved_index) {
            SCOPED_TRACE(moved_index);
            std::array elements = {runtime.create_value<node>(1, runtime.create_object<node>(int64_t{4})), runtime.create_value<node>(int64_t{2}), runtime.create_value<node>(int64_t{3})};

            {
                const auto other = std::move(elements[moved_index]);
                EXPECT_EQ(get_count(runtime), 4);

                try {
                    (void) runtime.create_value<std::array<node, 3>>(std::move(elements));
                    ADD_FAILURE() << "no error";
                } catch (const shade::runtime_error &error) {
                    EXPECT_STREQ(error.what(), "A value that is null is used.");
                }

                //only the one that was moved still exists, and the first one has another node
                EXPECT_EQ(get_count(runtime), moved_index == 0 ? 2 : 1);
                EXPECT_EQ(other->value, moved_index == 0 ? 10 : static_cast<int64_t>(moved_index) + 1);
            }

            EXPECT_EQ(get_count(runtime), 0);
        }
    });
}

TEST(object_creator, fixed_array_with_elements_after_the_end) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);
    const auto nodes = runtime.create_value<std::array<node, 1>>(std::array{runtime.create_value<node>(1, runtime.create_object<node>(int64_t{2}))});
    std::array elements = {runtime.create_value<node>(int64_t{3})};
    EXPECT_EQ(get_count(runtime), 3);
    EXPECT_EQ(runtime.end(), 0);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<std::array<node, 1>>(std::move(elements)); }), "runtime: a function of the program cannot be called after `end`.");
    EXPECT_EQ((*nodes)[0].next->value, 2);
}

TEST(object_creator, wrong_use_of_values) {
    use([](runtime &runtime) {
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<node>(); }), "runtime: the struct `node` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<node>(5); }), "runtime: the struct `node` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<part>(5); }), "runtime: the struct `part` has no constructor with these parameters.");
        EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<std::array<node, 2>>(); }), "runtime: the struct `node` has no zero value.");
        EXPECT_NE(get_logic_error([&] { (void) runtime.create_value<unregistered>(); }).find("is not registered"), std::string::npos);
        EXPECT_NE(get_logic_error([&] { (void) runtime.create_value<std::array<unregistered_number, 2>>(); }).find("is not registered"), std::string::npos);
    });

    runtime runtime;
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<part>(); }), "runtime: this needs a program that has been loaded.");
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.create_value<part>(); }), "runtime: a function of the program can only be called after `run` has started.");
}

TEST(object_creator, constructor_of_a_value_that_ends_the_program) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);
    EXPECT_TRUE(runtime.create_value<failing>(1)->n);
    //the body of its destructor runs before the node is released
    EXPECT_EQ(get_count(runtime), 999);
    EXPECT_THROW((void) runtime.create_value<failing>(99), shade::program_exit);
    EXPECT_THROW((void) runtime.create_value<part>(), shade::program_exit);
    EXPECT_EQ(runtime.end(), 7);
    EXPECT_THROW((void) runtime.create_value<part>(), std::logic_error);
}

TEST(object_creator, origin_of_a_block) {
    runtime runtime;
    add_types(runtime);
    ASSERT_EQ(load_program(runtime, source, true), "");
    ASSERT_EQ(runtime.run(), 0);
    const auto numbers = runtime.create_array<int64_t>(2);
    const auto origins = runtime.get_memory_origins();

    ASSERT_EQ(origins.size(), 1);
    EXPECT_EQ(origins.front().file, "");
    EXPECT_EQ(origins.front().line, 0);
    EXPECT_EQ(origins.front().bytes, 16);
}

namespace {
    struct couple {
        int64_t sum;
    };

    //the parameters are released when the constructor ends
    constexpr std::string_view couple_source = "@preserve struct couple { i64 sum; constructor(node a, owned ref node b, node c) { sum = a.value + b.value + c.value; } }\n@preserve func add(node a, owned ref node b, node c) -> i64 { return a.value + b.value + c.value; }\n";
}

TEST(object_creator, argument_that_has_been_moved) {
    const auto add = [](runtime &runtime) {
        add_types(runtime);
        runtime.add_struct<couple>("couple").field<&couple::sum>("sum");
    };

    use_program(std::string(source) + std::string(couple_source), add, [](runtime &runtime) {
        //each of these receives a value, an object and another value
        const std::vector<std::function<int64_t(value<node>, owned_reference<node>, value<node>)>> calls = {
            runtime.find_function<int64_t(value<node>, owned_reference<node>, value<node>)>("add").value(),
            [&](value<node> first, owned_reference<node> second, value<node> third) { return runtime.create_object<couple>(std::move(first), std::move(second), std::move(third))->sum; },
            [&](value<node> first, owned_reference<node> second, value<node> third) { return runtime.create_value<couple>(std::move(first), std::move(second), std::move(third))->sum; }
        };

        for (size_t call = 0; call < calls.size(); ++call) {
            for (const size_t moved_index : {0, 1, 2}) {
                SCOPED_TRACE(std::to_string(call) + " with " + std::to_string(moved_index));
                std::array values = {runtime.create_value<node>(1, runtime.create_object<node>(int64_t{4})), runtime.create_value<node>(int64_t{2})};
                auto object = runtime.create_object<node>(int64_t{3});
                EXPECT_EQ(get_count(runtime), 4);

                if (moved_index == 2) {
                    EXPECT_EQ(calls[call](std::move(values[0]), std::move(object), std::move(values[1])), 15);
                } else {
                    const auto other = std::move(values[moved_index]);
                    const auto usage = runtime.get_memory_usage();

                    try {
                        (void) calls[call](std::move(values[0]), std::move(object), std::move(values[1]));
                        ADD_FAILURE() << "no error";
                    } catch (const shade::runtime_error &error) {
                        EXPECT_STREQ(error.what(), "A value that is null is used.");
                    }

                    //only the one that was moved still exists, and no block was requested
                    EXPECT_EQ(get_count(runtime), moved_index == 0 ? 2 : 1);
                    EXPECT_EQ(runtime.get_memory_usage().highest_bytes, usage.highest_bytes);
                    EXPECT_EQ(other->value, moved_index == 0 ? 10 : 2);
                }
            }

            EXPECT_EQ(get_count(runtime), 0);
        }
    });
}

TEST(object_creator, brace_with_a_number_is_an_element) {
    use([](runtime &runtime) {
        const auto one = runtime.create_array<int32_t>({5});
        ASSERT_EQ(one.get_length(), 1);
        EXPECT_EQ(one[0], 5);
        EXPECT_EQ(runtime.create_array<int32_t>({5, 6}).get_length(), 2);
        EXPECT_EQ(runtime.create_array<uint64_t>({5}).get_length(), 1);
        EXPECT_EQ(runtime.create_array<double>({2.5})[0], 2.5);
        EXPECT_EQ(runtime.create_array<bool>({true}).get_length(), 1);
        EXPECT_EQ(runtime.create_array<int32_t>({}).get_length(), 0);

        //every integer type is a length
        EXPECT_EQ(runtime.create_array<int32_t>(5).get_length(), 5);
        EXPECT_EQ(runtime.create_array<int32_t>(int8_t{5}).get_length(), 5);
        EXPECT_EQ(runtime.create_array<int32_t>(uint64_t{5}).get_length(), 5);
        EXPECT_THROW((void) runtime.create_array<int64_t>(-1), shade::runtime_error);
    });
}
