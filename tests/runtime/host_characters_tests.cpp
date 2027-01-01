//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>

#include "loaded_program.hpp"

using shade::array;
using shade::reference;
using shade::runtime;

namespace {
    constexpr char32_t replacement = 0xFFFD;

    /// Each number, and the character that it must become.
    const std::vector<std::pair<char32_t, char32_t>> characters = {
        {0, 0}, {0x7F, 0x7F}, {0x80, 0x80}, {0xD7FF, 0xD7FF}, {0xD800, replacement}, {0xDFFF, replacement}, {0xE000, 0xE000}, {0x10FFFF, 0x10FFFF}, {0x110000, replacement}, {static_cast<char32_t>(-1), replacement}
    };

    struct part {
        uint8_t id;
        char32_t character;
        std::array<char32_t, 2> more;
    };

    char32_t get_character(const uint32_t number) {
        return static_cast<char32_t>(number);
    }

    uint32_t get_number(const int8_t, const char32_t character, const int64_t) {
        return static_cast<uint32_t>(character);
    }

    std::array<char32_t, 2> swap(const std::array<char32_t, 2> values) {
        return {values[1], values[0]};
    }

    void replace_all(const array<char32_t> values, const reference<char32_t> last) {
        for (size_t index = 0; index < values.get_length(); ++index) {
            values[index] = U'é';
        }

        *last = U'😀';
    }

    part change(part value) {
        value.character = value.more[1];
        value.more[0] = U'x';

        return value;
    }

    part get_invalid_part() {
        return {.id = 1, .character = 0x110000, .more = {0xD800, U'a'}};
    }

    void add_part(runtime &runtime) {
        runtime.add_struct<part>("part").field<&part::id>("id").field<&part::character>("character").field<&part::more>("more");
    }

    constexpr std::string_view part_source = "struct part { u8 id; char character; char[2] more; }\n";
}

TEST(host_characters, result_of_a_host_function) {
    const auto add = [](runtime &runtime) { runtime.add_function<&get_character>("get_character"); };

    use_program("@external_host\nfunc get_character(u32 number) -> char;\n@preserve func get(u32 number) -> u32 { return u32(get_character(number)); }", add, [](runtime &runtime) {
        const auto get = runtime.find_function<uint32_t(uint32_t)>("get").value();

        for (const auto &[number, character] : characters) {
            EXPECT_EQ(get(number), static_cast<uint32_t>(character)) << static_cast<uint32_t>(number);
        }
    });
}

TEST(host_characters, argument_of_a_function_of_the_program) {
    use_program("@preserve func get_number(i8 a, char c, i64 b) -> u32 { return u32(c); } @preserve func get_same(char c) -> char { return c; }", [](runtime &) { }, [](runtime &runtime) {
        const auto get_number = runtime.find_function<uint32_t(int8_t, char32_t, int64_t)>("get_number").value();
        const auto get_same = runtime.find_function<char32_t(char32_t)>("get_same").value();

        for (const auto &[number, character] : characters) {
            EXPECT_EQ(get_number(-1, number, -1), static_cast<uint32_t>(character));
            EXPECT_EQ(static_cast<uint32_t>(get_same(number)), static_cast<uint32_t>(character));
        }
    });
}

TEST(host_characters, argument_of_a_host_function) {
    const auto add = [](runtime &runtime) { runtime.add_function<&get_number>("get_number"); };

    use_program("@external_host\nfunc get_number(i8 a, char c, i64 b) -> u32;\n@preserve func test() -> bool { return get_number(-1, 'b', -1) == 98 && get_number(-1, '\\u{10FFFF}', -1) == 0x10FFFF; }", add, [](runtime &runtime) {
        EXPECT_TRUE(runtime.find_function<bool()>("test").value()());
    });
}

TEST(host_characters, arrays_and_references) {
    const auto add = [](runtime &runtime) {
        runtime.add_function<&swap>("swap");
        runtime.add_function<&replace_all>("replace_all");
    };

    use_program(R"(
@external_host
func swap(char[2] values) -> char[2];
@external_host
func replace_all(char[] values, ref char last);
@preserve func test() -> i32 {
    char[2] a = swap({ 'a', 'b' });
    char[2] b; char last;
    replace_all(b, last);
    return i32(a[0] == 'b' && a[1] == 'a') + i32(b[0] == 'é' && b[1] == 'é') * 2 + i32(last == '😀') * 4;
}
@preserve func count(const char[] values) -> i32 { i32 result = 0; foreach (char c in values) { result += i32(c == 'é'); } return result; }
@preserve func first(ptr char values) -> char { return values[0]; }
)", add, [](runtime &runtime) {
        EXPECT_EQ(runtime.find_function<int32_t()>("test").value()(), 7);

        const auto values = runtime.create_array<char32_t>({U'é', U'a', U'é'});
        EXPECT_EQ(runtime.find_function<int32_t(array<const char32_t>)>("count").value()(values.borrow()), 2);
        EXPECT_EQ(runtime.create_array<char32_t>(3)[2], U'\0');

        char32_t character = U'q';
        EXPECT_EQ(runtime.find_function<char32_t(char32_t *)>("first").value()(&character), U'q');
    });
}

TEST(host_characters, field_of_a_struct) {
    const auto add = [](runtime &runtime) {
        add_part(runtime);
        runtime.add_function<&change>("change");
    };

    use_program(std::string(part_source) + "@external_host\nfunc change(part value) -> part;\n@preserve func test() -> bool { part p = change({ id = 5, character = 'a', more = { 'b', 'é' } }); return p.id == 5 && p.character == 'é' && p.more[0] == 'x'; }", add, [](runtime &runtime) {
        EXPECT_TRUE(runtime.find_function<bool()>("test").value()());
    });
}

//see /docs/runtime/strings.md#host
TEST(host_characters, character_inside_something_else_is_not_checked) {
    const auto add = [](runtime &runtime) {
        add_part(runtime);
        runtime.add_function<&get_invalid_part>("get_invalid_part");
    };

    use_program(std::string(part_source) + "@external_host\nfunc get_invalid_part() -> part;\n@preserve func get() -> u32 { return u32(get_invalid_part().character); } @preserve func first(char[2] values) -> u32 { return u32(values[0]); } @preserve func read(ref char c) -> u32 { return u32(c); }", add, [](runtime &runtime) {
        EXPECT_EQ(runtime.find_function<uint32_t()>("get").value()(), 0x110000);
        EXPECT_EQ((runtime.find_function<uint32_t(std::array<char32_t, 2>)>("first").value()({0xD800, 0})), 0xD800);

        char32_t character = 0xDFFF;
        EXPECT_EQ(runtime.find_function<uint32_t(reference<char32_t>)>("read").value()(character), 0xDFFF);
    });
}

TEST(host_characters, argument_of_a_constructor) {
    struct letter {
        char32_t character;
    };

    const auto add = [](runtime &runtime) { runtime.add_struct<letter>("letter").field<&letter::character>("character"); };

    use_program("@preserve struct letter { char character; constructor(char c) { character = c; } }", add, [](runtime &runtime) {
        for (const auto &[number, character] : characters) {
            EXPECT_EQ(static_cast<uint32_t>(runtime.create_object<letter>(number)->character), static_cast<uint32_t>(character));
        }
    });
}

TEST(host_characters, other_type_for_a_character) {
    runtime runtime;
    ASSERT_EQ(load_program(runtime, "@preserve func get(char c) -> char { return c; }"), "");
    ASSERT_TRUE(runtime.run());

    EXPECT_FALSE(runtime.find_function<uint32_t(uint32_t)>("get"));
    EXPECT_FALSE(runtime.find_function<char32_t(uint32_t)>("get"));
    EXPECT_TRUE(runtime.find_function<char32_t(char32_t)>("get"));
}
