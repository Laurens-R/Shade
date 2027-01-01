//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstddef>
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
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::array;
using shade::owned_array;
using shade::owned_reference;
using shade::reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

using namespace std::string_view_literals;

namespace {
    struct person {
        runtime_string name;
        int32_t id;
    };

    /// With a constant string, C++ can only copy it.
    struct label {
        const runtime_string text;
    };

    struct team {
        std::array<person, 2> members;
        std::array<runtime_string, 2> names;
        owned_array<runtime_string> others;
        owned_reference<person> leader;
    };

    constexpr std::string_view null_error = "A value that is null is used.";
    constexpr std::string_view bounds_error = "The index is out of bounds.";
    constexpr std::string_view memory_error = "There is no memory left.";

    constexpr std::string_view source = R"(
@preserve struct person { string name; i32 id; }
@preserve struct label { const string text; }
struct team { person[2] members; string[2] names; owned string[] others; owned ref person leader; }
@preserve struct named { string name; constructor(string n) { name = n; } constructor(person p, string[2] more) { name = p.name + more[0] + more[1]; } }
string kept = "kept";
func read(const ptr u8 p) -> string { return string(p); }
@preserve func make(string s) -> string { return read(ptr(s)); }
@preserve func literal() -> string { return "literal"; }
@preserve func nothing() -> string { return null; }
@preserve func get_kept() -> string { return kept; }
@preserve func keep(string s) { kept = s; }
@preserve func size(string s) -> i64 { return s == null ? -1 : i64(lengthof(s)); }
@preserve func join(i8 a, string b, f64 c, string d) -> string { return a + b + c + d; }
@preserve func read_reference(const ref string s) -> string { return s; }
@preserve func change(ref string s) { s += "!"; }
@preserve func join_all(const string[] texts) -> string { string all = ""; foreach (string text in texts) { all += text == null ? "?" : text; } return all; }
@preserve func change_first(string[] texts) { texts[0] = make("new"); }
@preserve func make_all(i32 count) -> owned string[] { owned string[] all := string[count]; for (i32 i = 0; i < count; i++) { all[i] = "text " + i; } return all; }
@preserve func take_all(owned string[] texts) -> i32 { return i32(lengthof(texts)); }
@preserve func make_pair() -> string[2] { return { make("a"), "b" }; }
@preserve func join_pair(string[2] pair) -> string { string all = pair[0] + pair[1]; pair[0] = make("other"); return all; }
@preserve func make_person(string name) -> person { return { name = make(name), id = 5 }; }
@preserve func join_person(person p, string s) -> string { string all = p.name + p.id + s; p.name = make("other"); return all; }
@preserve func make_label() -> label { return { text = make("label") }; }
@preserve func read_label(label l) -> string { return l.text; }
@preserve func read_people(const person[] people) -> string { return people[0].name + people[1].name; }
@preserve func make_people() -> owned person[] { return { make_person("p"), make_person("q") }; }
@preserve func make_team() -> team { return { members = { make_person("m"), make_person("n") }, names = { make("o"), null }, others := { make("r"), "s" }, leader := new person { name = make("l"), id = 1 } }; }
@preserve func join_team(team t) -> string { return t.members[1].name + t.names[0] + t.others[1] + t.leader.name; }
@preserve func fail(string s) { i32 zero = 0; keep(s + (1 / zero)); }
@preserve func stop(string s) { exit 7; }
)";

    void add_types(runtime &runtime) {
        runtime.add_struct<person>("person").field<&person::name>("name").field<&person::id>("id");
        runtime.add_struct<label>("label").field<&label::text>("text");
        runtime.add_struct<team>("team").field<&team::members>("members").field<&team::names>("names").field<&team::others>("others").field<&team::leader>("leader");
    }

    /// The result of a function of the program with this path.
    template <typename type, typename... argument_types>
    auto call(const runtime &runtime, const std::string_view path, argument_types &&...arguments) {
        return runtime.find_function<type>(path).value()(std::forward<argument_types>(arguments)...);
    }

    /// The host must have no value left at the end of the function.
    void use(const std::function<void(runtime &)> &function) {
        use_program(source, &add_types, function);
    }

    std::string get_error(const std::function<void()> &function) {
        try {
            function();
        } catch (const shade::runtime_error &error) {
            return error.what();
        }

        return "no error";
    }

    size_t get_block_count(const runtime &runtime) {
        return runtime.get_memory_usage().block_count;
    }
}

static_assert(std::is_nothrow_copy_constructible_v<runtime_string> && std::is_nothrow_move_constructible_v<runtime_string> && std::is_nothrow_copy_assignable_v<runtime_string> && std::is_nothrow_move_assignable_v<runtime_string>);
//a string is only made by the program or by `create_string`
static_assert(!std::is_constructible_v<runtime_string, std::string_view> && !std::is_constructible_v<runtime_string, const char *>);
static_assert(shade::host_type<person>::exists && !shade::host_type<person>::can_be_passed && shade::host_type<value<person>>::can_be_passed);
static_assert(!shade::host_type<std::array<runtime_string, 2>>::can_be_passed && shade::host_type<value<std::array<runtime_string, 2>>>::can_be_passed && !shade::host_type<value<runtime_string>>::can_be_passed);

TEST(runtime_string, members) {
    use([](runtime &runtime) {
        const auto text = runtime.create_string("héllo 😀");
        EXPECT_TRUE(text);
        EXPECT_EQ(text.length(), 7);
        EXPECT_EQ(text.get_text(), "héllo 😀");
        const std::u32string_view characters = U"héllo 😀";

        for (size_t index = 0; index < characters.size(); ++index) {
            EXPECT_EQ(static_cast<uint32_t>(text[index]), static_cast<uint32_t>(characters[index])) << index;
        }

        EXPECT_EQ(get_error([&] { (void) text[7]; }), bounds_error);
        EXPECT_EQ(get_error([&] { (void) text[static_cast<size_t>(-1)]; }), bounds_error);

        const auto ascii = runtime.create_string("a\0c"sv);
        EXPECT_EQ(ascii.length(), 3);
        EXPECT_EQ(ascii.get_text(), "a\0c"sv);
        EXPECT_EQ(static_cast<uint32_t>(ascii[1]), 0);
        EXPECT_EQ(static_cast<uint32_t>(ascii[2]), 'c');
        EXPECT_EQ(get_error([&] { (void) ascii[3]; }), bounds_error);
        //C can read it as well
        EXPECT_EQ(ascii.get_text().data()[3], '\0');
    });
}

TEST(runtime_string, null_and_empty) {
    use([](runtime &runtime) {
        for (const auto &text : {runtime_string(), runtime_string(nullptr), call<runtime_string()>(runtime, "nothing")}) {
            EXPECT_FALSE(text);
            EXPECT_EQ(get_error([&] { (void) text.length(); }), null_error);
            EXPECT_EQ(get_error([&] { (void) text[0]; }), null_error);
            EXPECT_EQ(get_error([&] { (void) text.get_text(); }), null_error);
            EXPECT_EQ(call<int64_t(runtime_string)>(runtime, "size", text), -1);
        }

        for (const auto &text : {runtime.create_string(""), runtime.create_string({})}) {
            EXPECT_TRUE(text);
            EXPECT_EQ(text.length(), 0);
            EXPECT_EQ(text.get_text(), "");
            EXPECT_EQ(get_error([&] { (void) text[0]; }), bounds_error);
            EXPECT_EQ(call<int64_t(runtime_string)>(runtime, "size", text), 0);
        }
    });
}

//see /docs/runtime/strings.md#valid-utf-8
TEST(runtime_string, bytes_that_are_not_valid) {
    use([](runtime &runtime) {
        EXPECT_EQ(runtime.create_string("a\xF0\x9F\x98" "b").get_text(), "a\xEF\xBF\xBD" "b");
        const auto text = runtime.create_string("\xED\xA0\x80\xFF");
        EXPECT_EQ(text.length(), 4);
        EXPECT_EQ(static_cast<uint32_t>(text[3]), 0xFFFD);
    });
}

TEST(runtime_string, copies_share_the_text) {
    use([](runtime &runtime) {
        const auto block_count = get_block_count(runtime);
        auto first = runtime.create_string("abc");
        const auto *const address = first.get_text().data();

        {
            const auto second = first;
            runtime_string third;
            third = second;
            EXPECT_EQ(third.get_text().data(), address);
            EXPECT_EQ(get_block_count(runtime), block_count + 1);
            first = nullptr;
            EXPECT_FALSE(first);
            EXPECT_EQ(third.get_text(), "abc");
            auto moved = std::move(third);
            EXPECT_FALSE(third);
            EXPECT_EQ(moved.get_text().data(), address);
            first = std::move(moved);
        }

        EXPECT_EQ(first.get_text(), "abc");
        EXPECT_EQ(get_block_count(runtime), block_count + 1);

        //a string that gets its own value keeps the text
        const auto &same = first;
        first = same;
        first = std::move(const_cast<runtime_string &>(same));
        EXPECT_EQ(first.get_text(), "abc");

        first = runtime.create_string("def");
        EXPECT_EQ(first.get_text(), "def");
        EXPECT_EQ(get_block_count(runtime), block_count + 1);
        first = {};
        EXPECT_EQ(get_block_count(runtime), block_count);
    });
}

TEST(runtime_string, parameters_and_results) {
    use([](runtime &runtime) {
        const auto text = runtime.create_string("é");
        EXPECT_EQ(call<runtime_string(int8_t, runtime_string, double, runtime_string)>(runtime, "join", int8_t{-1}, text, 0.5, runtime.create_string("x")).get_text(), "-1é0.5x");
        EXPECT_EQ(text.get_text(), "é");
        EXPECT_EQ(call<runtime_string(runtime_string)>(runtime, "make", text).get_text(), "é");
        EXPECT_EQ(call<int64_t(runtime_string)>(runtime, "size", runtime.create_string("abc")), 3);
    });
}

TEST(runtime_string, literals) {
    use([](runtime &runtime) {
        const auto block_count = get_block_count(runtime);

        for (int32_t count = 0; count < 3; ++count) {
            const auto text = call<runtime_string()>(runtime, "literal");
            const auto copy = text;
            EXPECT_EQ(copy.get_text(), "literal");
            EXPECT_EQ(call<int64_t(runtime_string)>(runtime, "size", copy), 7);
        }

        EXPECT_EQ(call<runtime_string()>(runtime, "literal").get_text(), "literal");
        EXPECT_EQ(get_block_count(runtime), block_count);
    });
}

TEST(runtime_string, text_of_a_variable_of_the_program) {
    use([](runtime &runtime) {
        call<void(runtime_string)>(runtime, "keep", runtime.create_string("one"));
        const auto one = call<runtime_string()>(runtime, "get_kept");
        call<void(runtime_string)>(runtime, "keep", runtime.create_string("two"));
        EXPECT_EQ(one.get_text(), "one");
        EXPECT_EQ(call<runtime_string()>(runtime, "get_kept").get_text(), "two");
        call<void(runtime_string)>(runtime, "keep", nullptr);
        EXPECT_FALSE(call<runtime_string()>(runtime, "get_kept"));
    });
}

TEST(runtime_string, references) {
    use([](runtime &runtime) {
        auto text = runtime.create_string("abc");
        const auto copy = text;
        EXPECT_EQ(call<runtime_string(reference<const runtime_string>)>(runtime, "read_reference", text).get_text(), "abc");
        call<void(reference<runtime_string>)>(runtime, "change", text);
        EXPECT_EQ(text.get_text(), "abc!");
        EXPECT_EQ(copy.get_text(), "abc");
    });
}

TEST(runtime_string, elements) {
    use([](runtime &runtime) {
        std::array texts = {runtime.create_string("a"), runtime_string(), runtime.create_string("bc")};
        EXPECT_EQ(call<runtime_string(array<const runtime_string>)>(runtime, "join_all", array<runtime_string>(texts.data(), texts.size())).get_text(), "a?bc");
        call<void(array<runtime_string>)>(runtime, "change_first", array(texts.data(), texts.size()));
        EXPECT_EQ(texts[0].get_text(), "new");

        const auto made = call<owned_array<runtime_string>(int32_t)>(runtime, "make_all", 3);
        ASSERT_EQ(made.get_length(), 3);
        EXPECT_EQ(made[2].get_text(), "text 2");
        made[2] = made[0];
        made[0] = nullptr;
        EXPECT_EQ(call<runtime_string(array<const runtime_string>)>(runtime, "join_all", made.borrow()).get_text(), "?text 1text 0");

        const auto zero = runtime.create_array<runtime_string>(2);
        EXPECT_FALSE(zero[0]);
        zero[1] = texts[0];
        EXPECT_EQ(call<int32_t(owned_array<runtime_string>)>(runtime, "take_all", runtime.create_array<runtime_string>({texts[0], texts[2], nullptr})), 3);
        EXPECT_EQ(texts[2].get_text(), "bc");
    });
}

TEST(runtime_string, fixed_array) {
    use([](runtime &runtime) {
        using pair = value<std::array<runtime_string, 2>>;
        auto made = call<pair()>(runtime, "make_pair");
        EXPECT_EQ((*made)[0].get_text(), "a");
        EXPECT_EQ((*made)[1].get_text(), "b");
        const auto first = (*made)[0];
        EXPECT_EQ(call<runtime_string(pair)>(runtime, "join_pair", std::move(made)).get_text(), "ab");

        auto created = runtime.create_value<std::array<runtime_string, 2>>();
        EXPECT_FALSE((*created)[1]);
        *created = {first, runtime.create_string("z")};
        auto moved = std::move(created);
        created = call<pair()>(runtime, "make_pair");
        EXPECT_EQ(call<runtime_string(pair)>(runtime, "join_pair", std::move(moved)).get_text(), "az");
        EXPECT_EQ(first.get_text(), "a");
    });
}

TEST(runtime_string, fields) {
    use([](runtime &runtime) {
        const auto name = runtime.create_string("p");
        auto made = call<value<person>(runtime_string)>(runtime, "make_person", name);
        EXPECT_EQ(made->name.get_text(), "p");
        //a copy of the struct in C++ shares the text as well
        const person copy = *made;
        made->name = runtime.create_string("q");
        EXPECT_EQ(copy.name.get_text(), "p");
        EXPECT_EQ(call<runtime_string(value<person>, runtime_string)>(runtime, "join_person", std::move(made), copy.name).get_text(), "q5p");

        const std::array people = {copy, person{.name = name, .id = 1}};
        EXPECT_EQ(call<runtime_string(array<const person>)>(runtime, "read_people", array(people.data(), people.size())).get_text(), "pp");
        EXPECT_EQ(call<owned_array<person>()>(runtime, "make_people")[1].name.get_text(), "q");
        const auto created = runtime.create_array<person>({copy, copy});
        EXPECT_EQ(created[1].name.get_text(), "p");
    });
}

TEST(runtime_string, constant_field) {
    use([](runtime &runtime) {
        auto made = call<value<label>()>(runtime, "make_label");
        auto moved = std::move(made);
        EXPECT_EQ(moved->text.get_text(), "label");
        moved = call<value<label>()>(runtime, "make_label");
        EXPECT_EQ(call<runtime_string(value<label>)>(runtime, "read_label", std::move(moved)).get_text(), "label");
        EXPECT_EQ(runtime.create_object<label>(label{.text = runtime.create_string("x")})->text.get_text(), "x");
    });
}

TEST(runtime_string, nested_struct) {
    use([](runtime &runtime) {
        auto made = call<value<team>()>(runtime, "make_team");
        EXPECT_EQ(made->members[0].name.get_text(), "m");
        EXPECT_EQ(made->names[0].get_text(), "o");
        EXPECT_EQ(made->others[0].get_text(), "r");
        made->others[1] = made->leader->name;
        made->names[0] = made->members[0].name;
        EXPECT_EQ(call<runtime_string(value<team>)>(runtime, "join_team", std::move(made)).get_text(), "nmll");
        //this one is released by the host
        (void) call<value<team>()>(runtime, "make_team");
    });
}

TEST(runtime_string, created_objects) {
    struct named {
        runtime_string name;
    };

    const auto add = [](runtime &runtime) {
        add_types(runtime);
        runtime.add_struct<named>("named").field<&named::name>("name");
    };

    use_program(source, add, [](runtime &runtime) {
        const auto name = runtime.create_string("n");
        EXPECT_EQ(runtime.create_object<person>(person{.name = name, .id = 3})->name.get_text(), "n");
        EXPECT_FALSE(runtime.create_object<person>()->name);
        EXPECT_EQ(runtime.create_object<named>(name)->name.get_text(), "n");
        EXPECT_EQ(runtime.create_value<named>(name)->name.get_text(), "n");
        auto pair = runtime.create_value<std::array<runtime_string, 2>>();
        *pair = {name, runtime.create_string("x")};
        EXPECT_EQ(runtime.create_object<named>(runtime.create_value<person>(person{.name = name, .id = 1}), std::move(pair))->name.get_text(), "nnx");
        EXPECT_THROW((void) runtime.create_object<named>(name, name), std::logic_error);
    });
}

TEST(runtime_string, types_of_functions) {
    use([](const runtime &runtime) {
        EXPECT_FALSE(runtime.find_function<int64_t(array<uint8_t>)>("size"));
        EXPECT_FALSE(runtime.find_function<int64_t(reference<runtime_string>)>("size"));
        EXPECT_FALSE(runtime.find_function<int32_t(runtime_string)>("size"));
        EXPECT_FALSE(runtime.find_function<runtime_string(reference<runtime_string>)>("read_reference"));
        EXPECT_FALSE(runtime.find_function<runtime_string(array<runtime_string>)>("join_all"));
        EXPECT_FALSE(runtime.find_function<runtime_string(value<std::array<runtime_string, 3>>)>("join_pair"));
    });
}

TEST(runtime_string, no_memory) {
    use([](runtime &runtime) {
        const auto usage = runtime.get_memory_usage();
        //a text of 3 bytes takes 20
        runtime.set_memory_limit(usage.bytes + 20);
        EXPECT_EQ(get_error([&] { (void) runtime.create_string("abcd"); }), memory_error);
        EXPECT_EQ(get_error([&] { (void) runtime.create_string("\xFF\xFF"); }), memory_error);
        EXPECT_EQ(runtime.create_string("abc").get_text(), "abc");
        EXPECT_EQ(runtime.create_string("\xFF").length(), 1);
    });
}

TEST(runtime_string, strings_that_are_left_after_the_end) {
    for (const bool is_debug_build : {true, false}) {
        runtime runtime;
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source, is_debug_build), "");
        ASSERT_EQ(runtime.run(), 0);

        auto made = runtime.create_string("made");
        auto literal = call<runtime_string()>(runtime, "literal");
        call<void(runtime_string)>(runtime, "keep", made);
        std::optional kept = call<value<person>(runtime_string)>(runtime, "make_person", made);
        ASSERT_EQ(runtime.end(), 0);

        //the memory exists until the destructor of the runtime
        {
            const auto copy = made;
            EXPECT_EQ(copy.get_text(), "made");
            const auto other = literal;
            EXPECT_EQ(other.get_text(), "literal");
        }

        EXPECT_EQ(made[3], U'e');
        EXPECT_EQ(get_block_count(runtime), 2);
        const person copy = **kept;
        kept.reset();
        EXPECT_EQ(copy.name.get_text(), "made");
        made = nullptr;
        literal = nullptr;
        EXPECT_EQ(get_block_count(runtime), 2);
        EXPECT_THROW((void) runtime.create_string("x"), std::logic_error);
    }
}

TEST(runtime_string, not_before_the_program_runs) {
    runtime runtime;
    EXPECT_THROW((void) runtime.create_string("x"), std::logic_error);
    ASSERT_EQ(load_program(runtime, "func f() { }"), "");
    EXPECT_THROW((void) runtime.create_string("x"), std::logic_error);
}

TEST(runtime_string, runtime_error_and_exit_in_a_call) {
    for (const std::string_view path : {"fail", "stop"}) {
        SCOPED_TRACE(path);
        runtime runtime;
        add_types(runtime);
        ASSERT_EQ(load_program(runtime, source), "");
        ASSERT_EQ(runtime.run(), 0);
        auto text = runtime.create_string("abc");
        const auto function = runtime.find_function<void(runtime_string)>(path).value();
        const bool is_exit = path == "stop";

        if (is_exit) {
            EXPECT_THROW(function(text), shade::program_exit);
        } else {
            EXPECT_NE(get_error([&] { function(text); }).find("An integer is divided by zero."), std::string::npos);
        }

        //the string can still be used, but nothing is released anymore
        const auto block_count = get_block_count(runtime);
        auto copy = text;
        text = nullptr;
        EXPECT_EQ(copy.get_text(), "abc");
        copy = nullptr;
        EXPECT_EQ(get_block_count(runtime), block_count);

        //every later call ends in the same way
        if (is_exit) {
            EXPECT_THROW((void) runtime.create_string("x"), shade::program_exit);
            EXPECT_THROW(function(copy), shade::program_exit);
        } else {
            EXPECT_THROW((void) runtime.create_string("x"), shade::runtime_error);
            EXPECT_THROW(function(copy), shade::runtime_error);
        }
    }
}

TEST(runtime_string, struct_without_a_string_as_a_value) {
    struct plain {
        int32_t id;
    };

    runtime runtime;
    runtime.add_struct<plain>("plain").field<&plain::id>("id");
    runtime.add_function<+[](value<plain>) { }>("f");
    EXPECT_NE(load_program(runtime, "struct plain { i32 id; }\n@external_host\nfunc f(plain a);").find("has nothing to release"), std::string::npos);
}

TEST(runtime_string, differences_with_the_program) {
    struct pair {
        runtime_string first;
        array<uint8_t> second;
    };

    runtime runtime;
    runtime.add_struct<pair>("pair").field<&pair::first>("first").field<&pair::second>("second");
    runtime.add_function<+[](runtime_string text) { return text; }>("f");
    const auto errors = load_program(runtime, "struct pair { u8[] first; string second; }\n@external_host\nfunc f(string a) -> i32;\n@external_host\nfunc g(const ref string a, string[2] b);");
    EXPECT_NE(errors.find("The field `first` of the struct `pair` has the type `string` in the host, and `u8[]` in the program."), std::string::npos) << errors;
    EXPECT_NE(errors.find("The field `second` of the struct `pair` has the type `u8[]` in the host, and `string` in the program."), std::string::npos) << errors;
    EXPECT_NE(errors.find("The function `f(string)` of the host returns `string`, and the program expects `i32`."), std::string::npos) << errors;
    EXPECT_NE(errors.find("The host has not registered `g(const ref string, string[2])`."), std::string::npos) << errors;
}

TEST(runtime_string, only_a_debug_build_checks_the_thread) {
    for (const bool is_debug_build : {true, false}) {
        runtime runtime;
        ASSERT_EQ(load_program(runtime, "func f() { }", is_debug_build), "");
        ASSERT_EQ(runtime.run(), 0);
        bool has_failed = false;

        std::thread([&] {
            try {
                (void) runtime.create_string("x");
            } catch (const std::logic_error &) {
                has_failed = true;
            }
        }).join();

        EXPECT_EQ(has_failed, is_debug_build);
    }
}
