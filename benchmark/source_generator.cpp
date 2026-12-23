//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include "source_generator.hpp"

namespace shade::benchmarks {
    /// `$` is the number of the module, and `$CALL` a call to the module before it.
    static constexpr std::string_view module_template = R"(
module part_$ {
    enum color { red, green, blue }

    // a value that is copied
    struct point {
        i32 x = 0;
        i32 y = 0;

        func add(const ref point other) {
            x += other.x;
            y += other.y;
        }

        func get_length() -> f64 {
            f64 width = x;
            f64 height = y;

            return width * width + height * height;
        }
    }

    // an object that owns other objects
    struct node {
        i32 value;
        point place;
        owned ref node next;

        constructor(i32 v) {
            value = v;
        }

        func get_last() -> ref node {
            ref node current := this;

            while (current.next !== null) {
                current := current.next;
            }

            return current;
        }

        func append(owned ref node other) {
            ref node last := get_last();
            last.next <- other;
        }
    }

    struct list<T> {
        owned T[] items;
        u64 count = 0;

        constructor(u64 capacity) {
            items := T[capacity];
        }

        func add(T value) {
            items[count] <- value;
            ++count;
        }

        func get(u64 index) -> ref T {
            return items[index];
        }
    }

    /* the code of this function depends on T */
    func choose<T>(bool is_first, T first, T second) -> T {
        if (is_first) {
            return first;
        }

        return second;
    }

    func create_chain(i32 size) -> owned ref node {
        owned ref node first := new node(0);

        for (i32 i = 1; i < size; ++i) {
            owned ref node next := new node(i);
            next.place = { x = i, y = i * 2 };
            first.append(<- next);
        }

        return first;
    }

    func sum(i32[] values, i32 limit) -> i64 {
        i64 total = 0;

        foreach (i32 value in values) {
            if (value < 0) {
                continue;
            } else if (value > limit && total > 0) {
                break;
            }

            total += value;
        }

        return total;
    }

    func count_primes(i32 maximum) -> i32 {
        i32 count = 0;

        for (i32 number = 2; number < maximum; ++number) {
            bool is_prime = true;

            for (i32 divisor = 2; divisor * divisor <= number; ++divisor) {
                if (number % divisor == 0) {
                    is_prime = false;
                    break;
                }
            }

            count += is_prime ? 1 : 0;
        }

        return count;
    }

    func each(i32[] values, ref func(i32) action) {
        foreach (i32 value in values) {
            action(value);
        }
    }

    func describe(i32 code, const ref string name) -> string {
        string result = "part $: ";

        if (code == 0) {
            result = result + "nothing";
        } else if (code < 0 || code > 1000) {
            result = result + "unknown";
        } else {
            result = result + name;
        }

        return result;
    }

    func run(i32 size) -> i64 {
        i32[4] numbers = { 1, size, size + 2, size << 2 };
        i64 total = sum(numbers, 100);
        each(numbers, [ref total](i32 value) { total += value; });

        list<i32> values = list<i32>(16);
        list<point> places = list<point>(16);
        values.add(size);
        places.add({ x = size, y = 1 });
        places.get(0).add({ x = 1, y = 1 });
        total += choose(size > 0, values.get(0), 5);

        owned ref node chain <- create_chain(size);
        owned ref node other <- chain;
        other.append(new node(count_primes(size)));
        total += other.get_last().value;

        string text = describe(size, "part");
        color shade = size > 1 ? color::red : color::blue;

        if (shade == color::red && text != "") {
            total += $CALL;
        }

        return total;
    }
}
)";

    static size_t count_lines(const std::string_view text) {
        return static_cast<size_t>(std::ranges::count(text, '\n'));
    }

    static void replace_all(std::string &text, const std::string_view searched_text, const std::string_view replacement) {
        for (size_t index = text.find(searched_text); index != std::string::npos; index = text.find(searched_text, index + replacement.length())) {
            text.replace(index, searched_text.length(), replacement);
        }
    }

    static void append_loop(std::string &source, const size_t remaining_depth) {
        source += "while (i < n) { i += 1; if (i == 5) { continue; } total += i * 2; ";

        if (remaining_depth > 1) {
            append_loop(source, remaining_depth - 1);
        }

        source += "}\n";
    }

    std::string source_generator::generate_program(const size_t line_count) {
        std::string source;
        size_t current_line_count = 0;

        for (size_t number = 0; current_line_count < line_count; ++number) {
            std::string module(module_template);
            replace_all(module, "$CALL", number == 0 ? "1" : "part_" + std::to_string(number - 1) + "::run(size - 1)");
            replace_all(module, "$", std::to_string(number));
            current_line_count += count_lines(module);
            source += module;
        }

        return source;
    }

    std::string source_generator::generate_loops(const size_t function_count, const size_t depth) {
        constexpr size_t loop_count = 8;
        std::string source;

        for (size_t number = 0; number < function_count; ++number) {
            source += "func loops_" + std::to_string(number) + "(i32 n) -> i32 { i32 i = 0; i32 total = 0;\n";

            for (size_t index = 0; index < loop_count / depth; ++index) {
                append_loop(source, depth);
            }

            source += "return total; }\n";
        }

        return source;
    }
} // shade::benchmarks
