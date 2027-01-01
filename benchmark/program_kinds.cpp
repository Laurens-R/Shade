//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "program_kinds.hpp"

#include <array>

namespace shade::benchmarks {
    static constexpr std::string_view mixed_template = R"(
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

    static constexpr std::string_view small_functions_template = R"(
module part_$ {
    func add(i32 a, i32 b) -> i32 {
        return a + b;
    }

    func subtract(i32 a, i32 b) -> i32 {
        return a - b;
    }

    func get_largest(i32 a, i32 b) -> i32 {
        return a > b ? a : b;
    }

    func is_between(i32 value, i32 low, i32 high) -> bool {
        return value >= low && value <= high;
    }

    func limit(i32 value, i32 low, i32 high) -> i32 {
        if (is_between(value, low, high)) {
            return value;
        }

        return value < low ? low : high;
    }

    func half(f64 value) -> f64 {
        return value / 2.0;
    }

    func average(f64 a, f64 b) -> f64 {
        return half(a + b);
    }

    func next(i32 value) -> i32 {
        return limit(add(value, 1), 0, 1000);
    }

    func run(i32 size) -> i64 {
        i32 value = add(subtract(size, 1), get_largest(size, 3));

        return i64(next(value)) + i64(average(value, size));
    }
}
)";

    static constexpr std::string_view large_functions_template = R"(
module part_$ {
    func run(i32 size) -> i64 {
        i64 total = size;
        i32 count = size;
        f64 scale = 1.0;
        i32[8] values = { 1, 2, 3, 4, 5, 6, 7, 8 };
$BODY
        return total + count;
    }
}
)";

    static constexpr std::string_view large_functions_statements = R"(
        i32 number_# = count + #;
        i64 result_# = total * 3 - number_#;

        if (number_# > 100 && result_# != 7) {
            count = number_# % 97;
            values[#index] += count;
        } else {
            scale = scale * 0.5 + f64(number_#);
        }

        total = (result_# ^ i64(values[#index])) % 1000003;
)";

    static constexpr std::string_view calculations_template = R"(
module part_$ {
    func multiply(i32 size) -> f64 {
        f64[64] a;
        f64[64] b;
        f64[64] c;

        for (i32 i = 0; i < 64; ++i) {
            a[i] = f64(i) * 0.5;
            b[i] = f64(64 - i) * 0.25;
        }

        for (i32 row = 0; row < 8; ++row) {
            for (i32 column = 0; column < 8; ++column) {
                f64 sum = 0.0;

                for (i32 k = 0; k < 8; ++k) {
                    sum += a[row * 8 + k] * b[k * 8 + column];
                }

                c[row * 8 + column] = sum / f64(size + 1);
            }
        }

        return c[0] + c[63];
    }

    func mix(u32 seed, i32 count) -> u32 {
        u32 state = seed;

        for (i32 i = 0; i < count; ++i) {
            state = state ^ (state << 13);
            state = state ^ (state >> 17);
            state = state ^ (state << 5);
        }

        return state;
    }

    func count_steps(i64 start) -> i32 {
        i64 value = start;
        i32 steps = 0;

        while (value > 1 && steps < 1000) {
            if (value % 2 == 0) {
                value = value / 2;
            } else {
                value = value * 3 + 1;
            }

            ++steps;
        }

        return steps;
    }

    func find_root(f64 value) -> f64 {
        f64 low = 0.0;
        f64 high = value + 1.0;

        for (i32 i = 0; i < 40; ++i) {
            f64 middle = (low + high) / 2.0;

            if (middle * middle > value) {
                high = middle;
            } else {
                low = middle;
            }
        }

        return low;
    }

    func run(i32 size) -> i64 {
        i64 total = i64(multiply(size)) + i64(mix(u32(size + 1), 8));

        return total + count_steps(size + 20) + i64(find_root(f64(size)) * 100.0);
    }
}
)";

    static constexpr std::string_view structs_and_arrays_template = R"(
module part_$ {
    struct point {
        i32 x = 0;
        i32 y = 0;

        func move_by(i32 dx, i32 dy) {
            x += dx;
            y += dy;
        }

        func get_distance(const ref point other) -> i32 {
            i32 dx = x - other.x;
            i32 dy = y - other.y;

            return dx * dx + dy * dy;
        }
    }

    struct box {
        point from;
        point to;
        i64[4] colors;
        bool is_visible = true;
    }

    func create_box(i32 size) -> box {
        box result;
        result.to = { x = size, y = size * 2 };
        result.colors[1] = size;

        return result;
    }

    func get_area(const ref box value) -> i32 {
        return (value.to.x - value.from.x) * (value.to.y - value.from.y);
    }

    func grow(ref box value, i32 amount) {
        value.from.move_by(-amount, -amount);
        value.to.move_by(amount, amount);
        value.is_visible = !value.is_visible;
    }

    func sum(box[] boxes) -> i64 {
        i64 total = 0;

        foreach (ref box value in boxes) {
            if (!value.is_visible) {
                continue;
            }

            foreach (i64 color in value.colors) {
                total += color;
            }

            total += get_area(value) + value.from.get_distance(value.to);
        }

        return total;
    }

    func run(i32 size) -> i64 {
        box[4] boxes;

        for (i32 i = 0; i < 4; ++i) {
            boxes[i] = create_box(size + i);
        }

        box copy = boxes[2];
        ref box last := boxes[3];
        grow(copy, 1);
        grow(last, 2);
        boxes[1] = copy;
        last.to.x = boxes[0].to.y;

        return sum(boxes);
    }
}
)";

    static constexpr std::string_view strings_template = R"(
module part_$ {
    func join(string first, string second) -> string {
        return first + ", " + second;
    }

    func describe(i32 number, f64 value, bool is_ready) -> string {
        string text = "number " + number + ", value " + value;

        if (is_ready) {
            text = text + " is ready";
        }

        return text + ".";
    }

    func count_letter(string text, char letter) -> i32 {
        i32 count = 0;

        foreach (char c in text) {
            if (c == letter) {
                ++count;
            }
        }

        return count;
    }

    func get_middle(string text) -> string {
        if (lengthof(text) < 3) {
            return text;
        }

        return substring(text, 1, lengthof(text) - 2);
    }

    func repeat(string text, i32 count) -> string {
        string result = "";

        for (i32 i = 0; i < count; ++i) {
            result = result + text;
        }

        return result;
    }

    func choose(string name) -> i32 {
        if (name == "first") {
            return 1;
        } else if (name == "second" || name == "part $") {
            return 2;
        }

        return name > "m" ? 3 : 4;
    }

    func run(i32 size) -> i64 {
        string text = join("part $", describe(size, 0.5, size > 2));
        string[3] names = { "first", get_middle(text), repeat("ab", 3) };
        i64 total = count_letter(text, 'a');

        foreach (string name in names) {
            total += choose(name) + i64(lengthof(name));
        }

        return total + (text[0] == 'p' ? 1 : 0);
    }
}
)";

    static constexpr std::string_view owned_objects_template = R"(
module part_$ {
    i32 count = 0;

    struct item {
        i32 id;
        string name;

        constructor(i32 i) {
            id = i;
            name = "item " + i;
            ++count;
        }

        destructor() {
            --count;
        }
    }

    struct tree {
        i32 key;
        owned ref tree left;
        owned ref tree right;
        owned ref item content;

        constructor(i32 k) {
            key = k;
            content := new item(k);
        }

        func insert(i32 k) {
            if (k < key) {
                if (left :== null) {
                    left := new tree(k);
                } else {
                    left.insert(k);
                }
            } else if (right :== null) {
                right := new tree(k);
            } else {
                right.insert(k);
            }
        }
    }

    struct shelf {
        owned ref item[] items;
        i32 used = 0;

        constructor(i32 size) {
            items := owned ref item[size];
        }

        func put(owned ref item value) {
            items[used] <- value;
            ++used;
        }

        func take() -> owned ref item {
            --used;
            owned ref item result <- items[used];

            return result;
        }
    }

    func replace(ref shelf target, i32 id) {
        owned ref item old <- target.take();
        old := new item(id);
        target.put(<- old);
    }

    func run(i32 size) -> i64 {
        owned ref tree root := new tree(size);
        shelf items = shelf(8);

        for (i32 i = 0; i < 6; ++i) {
            root.insert(i * 7 % 5);
            items.put(new item(i));
        }

        replace(items, 40);
        owned ref item last <- items.take();
        i64 total = last.id + count;
        root := null;

        return total + count;
    }
}
)";

    static constexpr std::string_view lambdas_template = R"(
module part_$ {
    struct button {
        i32 id = 0;
        owned ref func(i32) -> i32 on_click;

        func click(i32 value) -> i32 {
            return on_click :== null ? 0 : on_click(value + id);
        }
    }

    func apply(ref func(i32) -> i32 action, i32 value) -> i32 {
        return action(value);
    }

    func twice(i32 value) -> i32 {
        return value * 2;
    }

    func each(i32[] values, ref func(i32) action) {
        foreach (i32 value in values) {
            action(value);
        }
    }

    func create_adder(i32 amount) -> owned ref func(i32) -> i32 {
        return [amount](i32 value) -> i32 { return value + amount; };
    }

    func create_label(string name) -> owned ref func(i32) -> string {
        return [name](i32 value) -> string { return name + value; };
    }

    func run(i32 size) -> i64 {
        i32[4] numbers = { 1, 2, 3, size };
        i64 total = 0;
        i32 factor = 3;
        each(numbers, [ref total, factor](i32 value) { total += value * factor; });
        each(numbers, (i32 value) { total += apply((i32 x) -> i32 { return x + factor; }, value); });

        owned ref func(i32) -> i32 add <- create_adder(size);
        owned ref func(i32) -> string label <- create_label("part $ ");
        button first;
        first.id = size;
        first.on_click := [factor](i32 value) -> i32 { return value * factor; };
        ref func(i32) -> i32 chosen := size > 2 ? twice : null;

        if (chosen) {
            total += chosen(size);
        }

        total += apply(twice, 4) + apply(add, 5) + first.click(2);

        return total + i64(lengthof(label(size)));
    }
}
)";

    static constexpr std::string_view generic_code_template = R"(
module part_$ {
    struct small { i32 a = 1; }
    struct large { i64 a = 1; i64 b = 2; f64 c = 3.0; }

    struct pair<A, B> {
        A first;
        B second;

        func get_first() -> A { return first; }
        func set_second(B value) { second = value; }
    }

    struct stack<T> {
        owned T[] items;
        i32 count = 0;

        constructor(i32 size) {
            items := T[size];
        }

        func push(T value) {
            items[count] = value;
            ++count;
        }

        func pop() -> T {
            --count;
            return items[count];
        }
    }

    func exchange<T>(ref T a, ref T b) {
        T old = a;
        a = b;
        b = old;
    }

    func use<T>(T first, T second) -> T {
        stack<T> values = stack<T>(4);
        values.push(first);
        values.push(second);
        T a = values.pop();
        T b = values.pop();
        exchange(a, b);
        pair<T, i32> result = { first = a, second = 1 };
        result.set_second(values.count);

        return result.get_first();
    }

    func run(i32 size) -> i64 {
        small s = use(small(), { a = size });
        large l = use(large(), { a = size });
        i64 total = use(size, 2) + i64(use(0.5, f64(size)));
        total += use(i64(size), 3) + i64(use(u8(1), u8(2))) + i64(lengthof(use("a", "bc")));

        return total + s.a + l.a;
    }
}
)";

    static constexpr program_kind large_functions = {.name = "large functions", .module_template = large_functions_template, .statement_template = large_functions_statements, .statement_count = 40};

    std::span<const program_kind> get_program_kinds() {
        static constexpr std::array kinds = {
            program_kind{.name = "mixed", .module_template = mixed_template},
            program_kind{.name = "small functions", .module_template = small_functions_template},
            large_functions,
            program_kind{.name = "calculations", .module_template = calculations_template},
            program_kind{.name = "structs and arrays", .module_template = structs_and_arrays_template},
            program_kind{.name = "strings", .module_template = strings_template},
            program_kind{.name = "owned objects", .module_template = owned_objects_template},
            program_kind{.name = "lambdas", .module_template = lambdas_template},
            program_kind{.name = "generic code", .module_template = generic_code_template}
        };

        return kinds;
    }

    program_kind get_large_functions_kind() {
        return large_functions;
    }
} // shade::benchmarks
