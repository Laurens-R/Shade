//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "random_program.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <span>
#include <utility>

namespace {
    constexpr std::array<std::string_view, 12> type_names = {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64", "bool", "string"};

    //the index of an element is `n & 3`, which always fits
    constexpr size_t array_length = 4;
    constexpr size_t maximum_value_depth = 3;
    constexpr size_t maximum_block_depth = 3;
    constexpr size_t maximum_loop_depth = 2;

    /// What every program can use. The number of calls is limited, so that functions can call each other in a circle.
    constexpr std::string_view common = R"(@external_host func record(const i64 value);
@external_host func record_number(const f64 value);
@external_host func record_text(const string value);
@external_host func pass_object(owned ref object value) -> owned ref object;
i32 calls_left = 200;
func pass_number(i32 value) -> i32 { if (calls_left < -1000) { record(0); record(1); record(2); return pass_number(value - 1) + pass_number(1); } return value; }
enum color { red, green, blue, white }
struct point {
    i32 x = 1; u8 small = 2; f64 number = 0.5; string name = "p"; i64[4] list = { 5, 6, 7, 8 };
    func get_x() -> i32 { return x; }
    func get_sum() -> i64 { return i64(x) + i64(small) + list[0] + list[3]; }
    func move(i32 distance) { x += distance; small -= 1; list[distance & 3] += 1; }
}
struct object {
    i32 id; string label = "o"; owned ref object next;
    constructor(i32 n) { id = n; }
    destructor() { record(i64(id)); record_text(label); }
    func get_id() -> i32 { return id; }
}
func shorten(string text) -> string { if (lengthof(text) > 40) { return substring(text, 3, 10); } return text; }
func choose_text(bool condition, string a, string b) -> string { return condition ? a : b; }
func change_point(point p, i32 distance) -> point { p.move(distance); p.name = shorten(p.name + "+"); return p; }
func move_point(ref point p, i32 distance) { p.move(distance); p.number = p.number * 1.5 - 1.0; }
func apply(ref func(i32) -> i32 change, i32 value) -> i32 { return change(value) + change(value + 1); }
func sum_list(const i64[] items) -> i64 { i64 total = 0; for (i32 i = 0; i < i32(lengthof(items)); ++i) { total += items[i]; } return total; }
func make_object(i32 n) -> owned ref object { owned ref object made := new object(n); if (n % 3 == 0) { made.next := new object(n + 1); } return made; }
func take_object(owned ref object taken) -> i32 { return taken :== null ? -1 : taken.id; }
)";

    size_t get_bit_count(const size_t integer_kind) {
        return size_t{8} << (integer_kind % 4);
    }
}

random_program::random_program(const uint64_t seed) : p_random(seed) {
}

size_t random_program::get_below(const size_t end) {
    //the distributions of the standard library differ for each platform
    return static_cast<size_t>(p_random() % end);
}

bool random_program::has_chance(const size_t percentage) {
    return get_below(100) < percentage;
}

std::string random_program::choose(const std::initializer_list<std::string_view> texts) {
    return std::string(*std::next(texts.begin(), static_cast<ptrdiff_t>(get_below(texts.size()))));
}

std::string random_program::create_name(const std::string_view start) {
    return std::format("{}_{}", start, p_name_count++);
}

random_program::value_kind random_program::choose_kind() {
    //most code uses these
    if (has_chance(30)) {
        return value_kind::i32;
    }

    return static_cast<value_kind>(get_below(p_value_kind_count));
}

random_program::value_kind random_program::choose_integer_kind() {
    return static_cast<value_kind>(get_below(static_cast<size_t>(value_kind::u64) + 1));
}

random_program::visible_counts random_program::get_visible_counts() const {
    return {.variables = p_variables.size(), .arrays = p_arrays.size(), .points = p_points.size(), .objects = p_objects.size(), .functions = p_functions.size()};
}

void random_program::restore(const visible_counts &counts) {
    p_variables.resize(counts.variables);
    p_arrays.resize(counts.arrays);
    p_points.resize(counts.points);
    p_objects.resize(counts.objects);
    p_functions.resize(counts.functions);
}

void random_program::add_point(const std::string &name) {
    p_points.push_back(name);
    p_variables.push_back({.place = name + ".x", .kind = value_kind::i32});
    p_variables.push_back({.place = name + ".small", .kind = value_kind::u8});
    p_variables.push_back({.place = name + ".number", .kind = value_kind::f64});
    p_variables.push_back({.place = name + ".name", .kind = value_kind::text});
    p_arrays.push_back({.place = name + ".list", .element = value_kind::i64});
}

std::string random_program::create_literal(const value_kind kind) {
    if (kind == value_kind::text) {
        return choose({"\"\"", "\"a\"", "\"b\"", "\"text\"", "\"h€llo\""});
    }

    if (kind == value_kind::boolean) {
        return choose({"true", "false"});
    }

    if (kind == value_kind::f32 || kind == value_kind::f64) {
        return choose({"0.0", "1.0", "-1.0", "0.5", "2.0", "-2.5", "3.25", "100.0", "0.1", "1000000.0"});
    }

    const auto index = static_cast<size_t>(kind);
    const bool is_signed = kind <= value_kind::i64;
    const uint64_t largest = ~uint64_t{0} >> (64 - get_bit_count(index) + (is_signed ? 1 : 0));
    const std::array<uint64_t, 12> values = {0, 1, 2, 3, 4, 7, 8, 10, 16, 100, largest, uint64_t{1} << get_below(get_bit_count(index) - 1)};
    const uint64_t value = values[get_below(values.size())];

    return (is_signed && value != 0 && has_chance(30) ? "-" : "") + std::to_string(value);
}

std::string random_program::create_index() {
    if (has_chance(30)) {
        return std::to_string(get_below(array_length));
    }

    const auto value = choose_readable_place(value_kind::i32);

    //now and then, the index is out of bounds
    if (has_chance(2)) {
        return value;
    }

    return std::format("{} & 3", value);
}

std::string random_program::choose_place(const value_kind kind) {
    std::vector<std::string> places;

    for (const auto &variable : p_variables) {
        if (variable.kind == kind && variable.can_change) {
            places.push_back(variable.place);
        }
    }

    for (const auto &array : p_arrays) {
        if (array.element == kind) {
            places.push_back(std::format("{}[{}]", array.place, create_index()));
        }
    }

    return places.empty() ? "" : places[get_below(places.size())];
}

std::string random_program::choose_readable_place(const value_kind kind) {
    std::vector<std::string> places;

    for (const auto &variable : p_variables) {
        if (variable.kind == kind) {
            places.push_back(variable.place);
        }
    }

    //there is a variable of the module for each kind, and a newer one is more interesting
    const size_t count = has_chance(60) ? std::min<size_t>(places.size(), 4) : places.size();

    return places[places.size() - 1 - get_below(count)];
}

std::string random_program::create_call(const function &called, const size_t depth) {
    std::string call = called.name + "(";

    for (size_t index = 0; index < called.parameters.size(); ++index) {
        const auto [kind, is_reference] = called.parameters[index];
        call += index > 0 ? ", " : "";
        call += is_reference ? choose_place(kind) : create_value_or_literal(kind, depth);
    }

    return call + ")";
}

std::string random_program::create_function_call(const value_kind kind, const size_t depth) {
    std::vector<size_t> indexes;

    for (size_t index = 0; index < p_functions.size(); ++index) {
        if (p_functions[index].result == kind) {
            indexes.push_back(index);
        }
    }

    if (indexes.empty()) {
        return choose_readable_place(kind);
    }

    //a copy, because the list can change while the arguments are made
    const auto called = p_functions[indexes[get_below(indexes.size())]];

    return create_call(called, depth);
}

std::string random_program::create_integer(const value_kind kind, const size_t depth) {
    const std::string_view type = type_names[static_cast<size_t>(kind)];

    switch (get_below(18)) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4: {
            const auto left = create_value(kind, depth - 1);
            const auto operation = choose({"+", "-", "*", "&", "|", "^"});

            //on both sides, because the optimizer treats these in another way
            return has_chance(20) ? std::format("({} {} {})", create_literal(kind), operation, left) : std::format("({} {} {})", left, operation, create_value_or_literal(kind, depth - 1));
        }
        case 5:
            return std::format("({} {} {})", create_value(kind, depth - 1), choose({"<<", ">>"}), create_value_or_literal(kind, depth - 1));
        case 6:
        case 7: {
            const auto left = create_value(kind, depth - 1);
            const auto operation = choose({"/", "%"});

            if (has_chance(60)) {
                auto divisor = create_literal(kind);

                return std::format("({} {} {})", left, operation, divisor == "0" ? "8" : divisor);
            }

            //now and then, the divisor is 0
            return has_chance(10) ? std::format("({} {} {})", left, operation, create_value(kind, depth - 1)) : std::format("({} {} ({} | 1))", left, operation, create_value(kind, depth - 1));
        }
        case 8:
            return kind <= value_kind::i64 ? std::format("(- {})", create_value(kind, depth - 1)) : std::format("(~{})", create_value(kind, depth - 1));
        case 9:
        case 10:
            return std::format("{}({})", type, create_value(static_cast<value_kind>(get_below(static_cast<size_t>(value_kind::boolean) + 1)), depth - 1));
        case 11:
            return std::format("({} ? {} : {})", create_condition(depth - 1), create_value(kind, depth - 1), create_value_or_literal(kind, depth - 1));
        case 12: {
            const auto place = choose_place(kind);

            return place.empty() ? choose_readable_place(kind) : choose({"++", "--"}) + place;
        }
        case 13: {
            const auto place = choose_place(kind);

            return place.empty() ? choose_readable_place(kind) : place + choose({"++", "--"});
        }
        case 14:
            switch (get_below(5)) {
                case 0: return std::format("{}(lengthof({}))", type, create_text(depth - 1));
                case 1: return std::format("{}(u32(({} + \"x\")[0]))", type, create_text(depth - 1));
                case 2: return std::format("{}(color({} & 3))", type, create_value(value_kind::i32, depth - 1));
                case 3: return std::format("{}(sum_list({}))", type, "module_list");
                default: return std::format("{}(take_object(make_object({})))", type, create_value(value_kind::i32, depth - 1));
            }
        case 15:
            if (!p_points.empty()) {
                const auto &point = p_points[get_below(p_points.size())];

                return has_chance(50) ? std::format("{}({}.get_x())", type, point) : std::format("{}({}.get_sum())", type, point);
            }

            return choose_readable_place(kind);
        default:
            return create_function_call(kind, depth - 1);
    }
}

std::string random_program::create_float(const value_kind kind, const size_t depth) {
    const std::string_view type = type_names[static_cast<size_t>(kind)];

    switch (get_below(9)) {
        case 0:
        case 1:
        case 2:
        case 3:
            return std::format("({} {} {})", create_value(kind, depth - 1), choose({"+", "-", "*", "/", "%"}), create_value_or_literal(kind, depth - 1));
        case 4:
            return std::format("(- {})", create_value(kind, depth - 1));
        case 5:
            return std::format("({} ? {} : {})", create_condition(depth - 1), create_value(kind, depth - 1), create_value(kind, depth - 1));
        case 6:
        case 7:
            return std::format("{}({})", type, create_value(static_cast<value_kind>(get_below(static_cast<size_t>(value_kind::boolean) + 1)), depth - 1));
        default:
            return create_function_call(kind, depth - 1);
    }
}

std::string random_program::create_condition(const size_t depth) {
    if (depth == 0) {
        return choose_readable_place(value_kind::boolean);
    }

    switch (get_below(9)) {
        case 0:
        case 1:
        case 2:
        case 3: {
            auto kind = choose_kind();
            kind = kind == value_kind::boolean ? value_kind::i32 : kind;

            return std::format("({} {} {})", create_value(kind, depth - 1), choose({"==", "!=", "<", ">", "<=", ">="}), create_value_or_literal(kind, depth - 1));
        }
        case 4:
        case 5:
            return std::format("({} {} {})", create_condition(depth - 1), choose({"&&", "||"}), create_condition(depth - 1));
        case 6:
            return std::format("(!{})", create_condition(depth - 1));
        case 7:
            return create_function_call(value_kind::boolean, depth - 1);
        default:
            return choose_readable_place(value_kind::boolean);
    }
}

std::string random_program::create_text(const size_t depth) {
    if (depth == 0) {
        return choose_readable_place(value_kind::text);
    }

    switch (get_below(9)) {
        case 0:
        case 1:
            return std::format("({} + {})", create_text(depth - 1), create_value_or_literal(value_kind::text, depth - 1));
        case 2:
        case 3:
            return std::format("string({})", create_value(choose_integer_kind(), depth - 1));
        case 4:
            return std::format("({} ? {} : {})", create_condition(depth - 1), create_text(depth - 1), create_value_or_literal(value_kind::text, depth - 1));
        case 5:
            return std::format("choose_text({}, {}, {})", create_condition(depth - 1), create_value_or_literal(value_kind::text, depth - 1), create_text(depth - 1));
        case 6:
            return create_function_call(value_kind::text, depth - 1);
        default:
            return choose_readable_place(value_kind::text);
    }
}

std::string random_program::create_value(const value_kind kind, const size_t depth) {
    if (kind == value_kind::text) {
        return create_text(depth);
    }

    if (kind == value_kind::boolean) {
        return create_condition(depth);
    }

    if (depth == 0 || has_chance(20)) {
        return has_chance(80) ? choose_readable_place(kind) : std::format("{}[{}]", "module_list", create_index()).insert(0, std::format("{}(", type_names[static_cast<size_t>(kind)])) + ")";
    }

    return kind == value_kind::f32 || kind == value_kind::f64 ? create_float(kind, depth) : create_integer(kind, depth);
}

std::string random_program::create_value_or_literal(const value_kind kind, const size_t depth) {
    return has_chance(35) ? create_literal(kind) : create_value(kind, depth);
}

std::string random_program::create_result(const value_kind kind) {
    //functions that call each other could otherwise make a text that uses all memory
    return kind == value_kind::text ? std::format("shorten({})", create_text(2)) : create_value(kind, 2);
}

void random_program::add_record(const value_kind kind, const std::string &value) {
    if (kind == value_kind::text) {
        p_source += std::format("record_text({});\n", value);
    } else if (kind == value_kind::f32 || kind == value_kind::f64) {
        p_source += std::format("record_number(f64({}));\n", value);
    } else {
        p_source += std::format("record(i64({}));\n", value);
    }
}

void random_program::add_variable() {
    const auto kind = choose_kind();
    const auto name = create_name("a");
    const std::string_view type = type_names[static_cast<size_t>(kind)];

    //the zero value of a string is null, which many operations do not accept
    if (kind != value_kind::text && has_chance(15)) {
        p_source += std::format("{} {};\n", type, name);
    } else {
        p_source += std::format("{} {} = {};\n", type, name, kind == value_kind::text ? std::format("shorten({})", create_text(2)) : create_value_or_literal(kind, maximum_value_depth));
    }

    p_variables.push_back({.place = name, .kind = kind});
}

void random_program::add_array() {
    const auto kind = has_chance(20) ? value_kind::text : static_cast<value_kind>(get_below(static_cast<size_t>(value_kind::boolean)));
    const auto name = create_name("list");
    const std::string_view type = type_names[static_cast<size_t>(kind)];
    std::string values;

    for (size_t index = 0; index < array_length; ++index) {
        values += (index > 0 ? ", " : "") + (kind == value_kind::text ? std::format("shorten({})", create_text(1)) : create_value_or_literal(kind, 1));
    }

    if (has_chance(50)) {
        p_source += std::format("{}[{}] {} = {{ {} }};\n", type, array_length, name, values);
    } else {
        p_source += std::format("owned {}[] {} := {{ {} }};\n", type, name, values);
    }

    p_arrays.push_back({.place = name, .element = kind});
}

void random_program::add_point_variable() {
    const auto name = create_name("p");

    switch (get_below(4)) {
        case 0:
            p_source += std::format("point {};\n", name);
            break;
        case 1:
            p_source += std::format("point {} = {{ x = {}, number = {} }};\n", name, create_value_or_literal(value_kind::i32, 2), create_value_or_literal(value_kind::f64, 2));
            break;
        case 2:
            p_source += std::format("point {} = {};\n", name, p_points[get_below(p_points.size())]);
            break;
        default:
            p_source += std::format("point {} = change_point({}, {});\n", name, p_points[get_below(p_points.size())], create_value_or_literal(value_kind::i32, 2));
            break;
    }

    add_point(name);
}

void random_program::add_reference() {
    if (has_chance(20)) {
        const auto name = create_name("q");
        p_source += std::format("ref point {} := {};\n", name, p_points[get_below(p_points.size())]);
        add_point(name);

        return;
    }

    const auto kind = choose_kind();

    if (const auto place = choose_place(kind); !place.empty()) {
        const auto name = create_name("r");
        p_source += std::format("ref {} {} := {};\n", type_names[static_cast<size_t>(kind)], name, place);
        p_variables.push_back({.place = name, .kind = kind});
    }
}

void random_program::add_object() {
    if (!p_objects.empty() && has_chance(50)) {
        const auto &object = p_objects[get_below(p_objects.size())];

        switch (get_below(6)) {
            case 0:
                p_source += std::format("{} := new object({});\n", object, create_value_or_literal(value_kind::i32, 2));
                return;
            case 1:
                p_source += std::format("{} <- make_object({});\n", object, create_value_or_literal(value_kind::i32, 2));
                return;
            case 2:
                p_source += std::format("{}.label = shorten({});\n", object, create_text(2));
                return;
            case 3:
                //the host releases a part of it
                p_source += std::format("{0} <- pass_object(<- {0});\n", object);
                return;
            case 4:
                p_source += std::format("{0}.id += {0}.get_id() + {1};\n", object, create_value_or_literal(value_kind::i32, 1));
                return;
            default:
                p_source += std::format("{}.next := {};\n", object, has_chance(50) ? "null" : std::format("new object({})", create_value_or_literal(value_kind::i32, 1)));
                return;
        }
    }

    const auto name = create_name("o");
    p_source += std::format("owned ref object {} {}({});\n", name, choose({":= new object", "<- make_object"}), create_value_or_literal(value_kind::i32, 2));
    p_objects.push_back(name);
}

void random_program::add_lambda() {
    const auto counts = get_visible_counts();
    const auto name = create_name("f");
    const auto parameter = create_name("n");
    const auto kind = has_chance(60) ? value_kind::i32 : choose_kind();
    const std::string_view type = type_names[static_cast<size_t>(kind)];
    p_variables.push_back({.place = parameter, .kind = kind});

    //a lambda can change what it captures
    const auto place = choose_place(value_kind::i32);
    const auto change = has_chance(30) ? std::format("{} += {}; ", place, create_value_or_literal(value_kind::i32, 1)) : "";
    const auto value = create_result(kind);
    p_source += std::format("ref func({0}) -> {0} {1} := ({0} {2}) -> {0} {{ {3}return {4}; }};\n", type, name, parameter, change, value);
    restore(counts);

    if (kind == value_kind::i32 && has_chance(40)) {
        p_source += std::format("record(i64(apply({}, {})));\n", name, create_value_or_literal(kind, 1));
    }

    p_functions.push_back({.name = name, .parameters = {{.kind = kind}}, .result = kind});
}

void random_program::add_assignment() {
    if (has_chance(10)) {
        const auto &target = p_points[get_below(p_points.size())];
        const auto &source = p_points[get_below(p_points.size())];

        switch (get_below(3)) {
            case 0:
                p_source += std::format("{} = {};\n", target, source);
                return;
            case 1:
                p_source += std::format("{} = change_point({}, {});\n", target, source, create_value_or_literal(value_kind::i32, 1));
                return;
            default:
                p_source += std::format("move_point({}, {});\n", target, create_value_or_literal(value_kind::i32, 1));
                return;
        }
    }

    const auto kind = choose_kind();
    const auto place = choose_place(kind);

    if (place.empty()) {
        return;
    }

    if (kind == value_kind::text) {
        p_source += has_chance(40) ? std::format("{} = {};\n", place, choose_readable_place(kind)) : std::format("{} = shorten({});\n", place, create_text(maximum_value_depth));
    } else if (kind == value_kind::boolean || has_chance(50)) {
        p_source += std::format("{} = {};\n", place, create_value_or_literal(kind, maximum_value_depth));
    } else {
        const bool is_float = kind == value_kind::f32 || kind == value_kind::f64;
        p_source += std::format("{} {} {};\n", place, is_float ? choose({"+=", "-=", "*="}) : choose({"+=", "-=", "*=", "&=", "|=", "^=", "<<=", ">>="}), create_value_or_literal(kind, 2));
    }
}

void random_program::add_if(const size_t depth) {
    p_source += std::format("if ({}) {{\n", create_condition(2));
    add_block(depth - 1);

    if (has_chance(20)) {
        p_source += std::format("}} else if ({}) {{\n", create_condition(2));
        add_block(depth - 1);
    }

    if (has_chance(50)) {
        p_source += "} else {\n";
        add_block(depth - 1);
    }

    p_source += "}\n";
}

void random_program::add_loop(const size_t depth) {
    const auto counts = get_visible_counts();
    const auto name = create_name("i");
    const size_t end = 1 + get_below(6);
    ++p_loop_depth;

    if (has_chance(65)) {
        p_source += std::format("for (i32 {0} = 0; {0} < {1}; ++{0}) {{\n", name, end);
    } else {
        p_source += std::format("i32 {0} = {1};\nwhile ({0} > 0 && {2}) {{\n--{0};\n", name, end, has_chance(50) ? "true" : create_condition(2));
    }

    p_variables.push_back({.place = name, .kind = value_kind::i32, .can_change = false});
    add_block(depth - 1);
    p_source += "}\n";
    --p_loop_depth;
    restore(counts);
}

void random_program::add_loop_over_array(const size_t depth) {
    const auto counts = get_visible_counts();
    const auto array = p_arrays[get_below(p_arrays.size())];
    const auto name = create_name("e");
    ++p_loop_depth;
    p_source += std::format("foreach ({}{} {} in {}) {{\n", has_chance(50) ? "ref " : "", type_names[static_cast<size_t>(array.element)], name, array.place);
    p_variables.push_back({.place = name, .kind = array.element});
    add_block(depth - 1);
    p_source += "}\n";
    --p_loop_depth;
    restore(counts);
}

void random_program::add_loops_over_grid() {
    constexpr size_t row_count = 5;
    constexpr size_t column_count = 3;
    const auto number = p_name_count++;
    const auto type = choose({"i32", "i64", "f64", "u8"});
    const bool is_dynamic = has_chance(40);

    //a limit that the compiler does not know is the length, or comes from a function
    const auto create_header = [&](const std::string &name, const size_t end, const std::string &length) {
        const bool is_unsigned = has_chance(25);
        const auto counter_type = is_unsigned ? std::string("u64") : choose({"i32", "i64", "i8"});
        const size_t start = get_below(3);
        const auto known_limit = std::to_string(end + (has_chance(3) ? 1 : 0) - (has_chance(25) ? 1 : 0));
        const auto limit = has_chance(60) ? known_limit : is_unsigned && !length.empty() ? length : std::format("{}(pass_number({}))", counter_type, known_limit);

        return std::format("for ({0} {1} = {2}; {1} < {3}; {4})", counter_type, name, start, limit, has_chance(80) ? "++" + name : std::format("{} += 2", name));
    };

    const auto grid = std::format("grid_{}", number);
    const auto other = std::format("other_{}", number);
    const auto line = std::format("line_{}", number);
    const auto x = std::format("x_{}", number);
    const auto y = std::format("y_{}", number);
    const auto total = std::format("total_{}", number);
    const auto row_length = is_dynamic ? std::format("lengthof({})", grid) : std::string();

    for (const auto &name : {grid, other}) {
        p_source += is_dynamic ? std::format("owned {0}[][{2}] {1} := {0}[pass_number({3})][{2}];\n", type, name, column_count, row_count) : std::format("{0}[{3}][{2}] {1};\n", type, name, column_count, row_count);
    }

    p_source += std::format("{}[{}] {};\n{} {} = {};\n", type, row_count, line, type, total, has_chance(50) ? "0" : "1");
    p_source += std::format("for (i32 {1} = 0; {1} < {3}; ++{1}) {{ for (i32 {0} = 0; {0} < {2}; ++{0}) {{ {4}[{1}][{0}] = {5}({1} * 7 + {0} + 1); }} }}\n", x, y, column_count, row_count, grid, type);

    const auto element = std::format("{}[{}][{}]", grid, y, x);
    const auto other_element = std::format("{}[{}][{}]", other, y, x);
    const auto outer = create_header(has_chance(60) ? x : y, 0, "");
    const bool is_column_first = outer.contains(" " + x + " ");
    const auto outer_header = is_column_first ? create_header(x, column_count, "") : create_header(y, row_count, row_length);
    const auto inner_header = is_column_first ? create_header(y, row_count, row_length) : create_header(x, column_count, "");

    p_source += std::format("{} {{\n{} {{\n", outer_header, inner_header);

    for (size_t count = 1 + get_below(2); count > 0; --count) {
        switch (get_below(8)) {
            case 0: p_source += std::format("{} += {};\n", total, element); break;
            case 1: p_source += std::format("{} = {} * {} + 1;\n", total, total, element); break;
            case 2: p_source += std::format("{} += {} * {}(calls_left);\n", other_element, element, type); break;
            case 3: p_source += std::format("{0} = {0} * 3 + {1}({2});\n", element, type, x); break;
            case 4: p_source += std::format("{}[{}] += {};\n", line, y, element); break;
            case 5: p_source += std::format("if ({} > 9) {{ {}; }}\n", element, choose({"break", "continue", "record(5)"})); break;
            case 6: p_source += std::format("{}[{} {} 1] = {};\n", line, y, has_chance(50) ? "+" : "-", element); break;
            default: p_source += std::format("{} += {} / {}(calls_left + 300) + {};\n", total, element, type, other_element); break;
        }
    }

    p_source += std::format("}}\n{}}}\n", has_chance(20) ? "record(6);\n" : "");
    p_source += std::format("for (i32 {0} = 0; {0} < {1}; ++{0}) {{ record_number(f64({2}[{0}])); record_number(f64({3}[{0}][1])); record_number(f64({4}[{0}][2])); }}\nrecord_number(f64({5}));\n", y, row_count, line, grid, other, total);
}

void random_program::add_jump() {
    if (p_loop_depth > 0 && has_chance(70)) {
        p_source += std::format("if ({}) {{ {}; }}\n", create_condition(2), choose({"break", "continue"}));
    } else if (has_chance(97)) {
        p_source += std::format("if ({}) {{ return {}; }}\n", create_condition(2), create_result(p_result));
    } else {
        p_source += std::format("if ({}) {{ exit {}; }}\n", create_condition(2), 1 + get_below(100));
    }
}

void random_program::add_statement(const size_t depth) {
    if (has_chance(15)) {
        add_dense_code();
        return;
    }

    if (has_chance(8)) {
        add_call_of_dense_function();
        return;
    }

    if (has_chance(8)) {
        add_pixel();
        return;
    }

    if (has_chance(6)) {
        add_loops_over_grid();
        return;
    }

    const size_t number = get_below(100);

    if (number < 18) {
        add_variable();
    } else if (number < 42) {
        add_assignment();
    } else if (number < 50) {
        const auto kind = choose_kind();
        add_record(kind, create_value(kind, maximum_value_depth));
    } else if (number < 55) {
        add_array();
    } else if (number < 60) {
        add_point_variable();
    } else if (number < 65) {
        add_reference();
    } else if (number < 70) {
        add_object();
    } else if (number < 75) {
        add_lambda();
    } else if (number < 80) {
        add_jump();
    } else if (depth == 0) {
        add_assignment();
    } else if (number < 90) {
        add_if(depth);
    } else if (p_loop_depth == maximum_loop_depth) {
        add_assignment();
    } else if (number < 96) {
        add_loop(depth);
    } else {
        add_loop_over_array(depth);
    }
}

void random_program::add_block(const size_t depth) {
    const auto counts = get_visible_counts();
    const size_t count = 1 + get_below(5);

    for (size_t index = 0; index < count; ++index) {
        add_statement(depth);
    }

    restore(counts);
}

std::string random_program::create_simple_value(const value_kind kind, const std::vector<std::string> &places) {
    const auto choose_operand = [&] {
        return places[get_below(places.size())];
    };

    const auto left = choose_operand();

    if (kind == value_kind::text) {
        return has_chance(75) ? left : "\"new\" + string(calls_left)";
    }

    if (has_chance(35)) {
        return left;
    }

    const auto right = has_chance(50) ? choose_operand() : create_literal(kind);

    if (kind == value_kind::boolean) {
        return std::format("{} {} {}", left, choose({"&&", "||", "==", "!="}), right);
    }

    if (kind == value_kind::f32 || kind == value_kind::f64) {
        return std::format("{} {} {}", left, choose({"+", "-", "*", "/", "%"}), right);
    }

    if (has_chance(20)) {
        return std::format("{} {} ({} | 1)", left, choose({"/", "%"}), choose_operand());
    }

    //a conversion to another type and back only keeps the lowest bits
    if (has_chance(10)) {
        const std::string_view type = type_names[static_cast<size_t>(kind)];

        return std::format("{}({}({}))", type, type_names[static_cast<size_t>(choose_integer_kind())], left);
    }

    return std::format("{} {} {}", left, choose({"+", "-", "*", "&", "|", "^", "<<", ">>"}), right);
}

void random_program::add_simple_statements(const value_kind kind, const std::vector<std::string> &places) {
    const size_t count = 5 + get_below(10);

    for (size_t index = 0; index < count; ++index) {
        const auto &target = places[get_below(places.size())];
        const auto assignment = std::format("{} = {};", target, create_simple_value(kind, places));

        if (has_chance(12)) {
            p_source += std::format("if ({} {} {}) {{ {} }}\n", places[get_below(places.size())], choose({"==", "!="}), places[get_below(places.size())], assignment);
        } else if (has_chance(15)) {
            //without a call or a check, the optimizer makes a `select` of it
            const bool has_order = kind != value_kind::text && kind != value_kind::boolean;
            const auto operation = has_order ? choose({"==", "!=", "<", ">", "<=", ">="}) : choose({"==", "!="});
            p_source += std::format("{} = {} {} {} ? {} : {};\n", target, places[get_below(places.size())], operation, places[get_below(places.size())], places[get_below(places.size())], create_simple_value(kind, places));
        } else {
            p_source += assignment + "\n";
        }
    }
}

void random_program::add_dense_code() {
    const auto kind = has_chance(15) ? value_kind::text : choose_kind();
    const std::string_view type = type_names[static_cast<size_t>(kind)];
    std::vector<std::string> places;
    std::vector<std::string> indexes;
    p_source += "{\n";

    //the text of a literal is never released, and this one is
    if (kind == value_kind::text) {
        p_source += "module_string = \"old\" + string(calls_left);\n";
    }

    for (size_t index = 0; index < 3; ++index) {
        const auto name = create_name("d");
        //a copy of a text uses the same text again, so nothing is made
        const auto value = kind == value_kind::text && has_chance(80) ? choose({"module_string", "list_string[1]"}) : create_literal(kind);
        p_source += std::format("{} {} = {};\n", type, name, value);
        places.push_back(name);
    }

    for (size_t index = 0; index < 2; ++index) {
        const auto name = create_name("k");
        //the compiler does not know that the last one is out of bounds, but the optimizer does
        const auto value = has_chance(50) ? choose_readable_place(value_kind::i32) + " & 3" : std::to_string(has_chance(2) ? array_length : get_below(array_length));
        p_source += std::format("i32 {} = {};\n", name, value);
        indexes.push_back(name);
    }

    const auto array = has_chance(50) ? std::format("list_{}", type) : create_name("l");

    if (!array.starts_with("list_")) {
        p_source += std::format("{}[{}] {} = {{ {}, {}, {}, {} }};\n", type, array_length, array, places[0], places[1], create_literal(kind), places[2]);
    }

    for (const auto &index : indexes) {
        places.push_back(std::format("{}[{}]", array, index));
    }

    places.push_back(std::format("{}[{}]", array, get_below(array_length)));
    places.push_back(std::format("module_{}", type));

    if (has_chance(60)) {
        const auto name = create_name("r");
        p_source += std::format("ref {} {} := {};\n", type, name, places[get_below(places.size())]);
        places.push_back(name);
    }

    if (const auto place = choose_place(kind); has_chance(40)) {
        places.push_back(place);
    }

    if (has_chance(25)) {
        const auto name = create_name("i");
        p_source += std::format("for (i32 {0} = 0; {0} < 4; ++{0}) {{\n", name);
        places.push_back(std::format("{}[{}]", array, name));
        add_simple_statements(kind, places);
        places.pop_back();
        p_source += "}\n";
    }

    add_simple_statements(kind, places);

    //a text that was released too early gets another content as soon as a new one takes its memory
    if (kind == value_kind::text) {
        p_source += "list_string[1] = \"new\" + string(calls_left);\nmodule_string = \"now\" + string(calls_left);\nlist_string[2] = \"end\" + string(calls_left);\n";
    }

    for (const auto &place : places) {
        add_record(kind, place);
    }

    p_source += "}\n";
}

void random_program::add_call_of_dense_function() {
    const auto &[name, kind] = p_dense_functions[get_below(p_dense_functions.size())];
    const auto first = choose_place(kind);
    const auto second = has_chance(40) ? first : choose_place(kind);
    add_record(kind, std::format("{}({}, {}, list_{}, {})", name, first, second, type_names[static_cast<size_t>(kind)], create_index()));
}

void random_program::add_dense_function(const size_t number) {
    const auto kind = choose_kind();
    const auto name = std::format("dense_{}", number);
    const std::string_view type = type_names[static_cast<size_t>(kind)];
    add_macro_attribute();
    p_source += std::format("func {0}(ref {1} a, ref {1} b, {1}[] list, i32 k) -> {1} {{\n{1} c = {2};\n", name, type, has_chance(50) ? "a" : create_literal(kind));
    add_simple_statements(kind, {"a", "b", "c", "list[k]", "list[1]", std::format("list_{}[k]", type), std::format("module_{}", type)});
    p_source += "return c;\n}\n";
    p_dense_functions.push_back({.name = name, .kind = kind});
}

std::vector<random_program::variable> random_program::create_pixel_fields(const std::string &start) {
    std::vector<variable> fields;

    for (const auto &[name, kind] : p_pixel_fields) {
        fields.push_back({.place = std::format("{}{}", start, name), .kind = kind});
    }

    return fields;
}

void random_program::add_field_statements(const std::vector<variable> &places) {
    const auto choose_operand = [&] {
        return places[get_below(places.size())].place;
    };

    const size_t count = 3 + get_below(8);

    for (size_t index = 0; index < count; ++index) {
        const auto &[place, kind, can_change] = places[get_below(places.size())];

        if (!can_change) {
            continue;
        }

        const std::string_view type = type_names[static_cast<size_t>(kind)];

        switch (get_below(12)) {
            case 0:
                p_source += std::format("record(i64({}));\n", choose_operand());
                break;
            case 1:
                //the check stays, but never fails
                p_source += std::format("{} = {}(1000 / (i32({}) | 1));\n", place, type, choose_operand());
                break;
            case 2:
                p_source += std::format("if (i32({}) > 5) {{ {} = {}; }}\n", choose_operand(), place, create_literal(kind));
                break;
            case 3:
            case 4:
                p_source += std::format("{} += {}({});\n", place, type, choose_operand());
                break;
            case 5:
            case 6:
            case 7:
                p_source += std::format("{} = {}({});\n", place, type, choose_operand());
                break;
            default:
                p_source += std::format("{} = {};\n", place, create_literal(kind));
                break;
        }
    }
}

void random_program::add_pixel_definitions() {
    const variable number = {.place = "n", .kind = value_kind::i32, .can_change = false};
    auto places = create_pixel_fields("");
    places.push_back(number);
    p_source += "struct pixel {\ni32 red; u8 green = 3; i64 blue; f64 alpha = 0.5;\n";
    add_macro_attribute();
    p_source += "constructor(i32 n = 2) {\n";
    add_field_statements(places);
    p_source += "}\n}\n";

    places = create_pixel_fields("a.");
    places.append_range(create_pixel_fields("b."));
    places.push_back(number);
    add_macro_attribute();
    p_source += "func mix_pixels(ref pixel a, ref pixel b, i32 n) {\n";
    add_field_statements(places);
    p_source += "}\n";

    places = create_pixel_fields("p.");
    places.push_back(number);
    add_macro_attribute();
    p_source += "func change_pixel(pixel p, i32 n) -> pixel {\n";
    add_field_statements(places);
    p_source += "return p;\n}\n";
}

void random_program::add_pixel() {
    const auto value = create_value_or_literal(value_kind::i32, 2);

    switch (get_below(8)) {
        case 0: {
            const auto name = create_name("x");
            p_source += std::format("pixel {} = pixel({});\n", name, value);
            p_variables.append_range(create_pixel_fields(name + "."));

            return;
        }
        case 1:
            p_source += std::format("list_pixel[{}] = pixel({});\n", create_index(), value);
            return;
        case 2: {
            const auto name = create_name("x");
            p_source += std::format("owned ref pixel {} := new pixel({});\n", name, value);
            p_source += has_chance(50) ? std::format("mix_pixels({0}, {0}, {1});\n", name, create_value_or_literal(value_kind::i32, 1)) : "";

            for (const auto &field : create_pixel_fields(name + ".")) {
                add_record(field.kind, field.place);
            }

            p_source += std::format("list_pixel[{}] = {};\n", create_index(), name);
            return;
        }
        case 3: {
            const auto name = create_name("x");
            p_source += std::format("pixel[{}] {};\n{}[{}] = pixel({});\nlist_pixel[{}] = {}[{}];\n", array_length, name, name, create_index(), value, create_index(), name, create_index());
            return;
        }
        case 4:
        case 5:
        case 6:
            add_copied_pixels(value);
            return;
        default:
            p_source += std::format("mix_pixels(list_pixel[{}], list_pixel[{}], {});\n", create_index(), create_index(), value);
            return;
    }
}

void random_program::add_copied_pixels(const std::string &value) {
    const auto first = create_name("x");
    const auto second = create_name("x");
    auto places = create_pixel_fields(first + ".");
    p_source += std::format("pixel {} = list_pixel[{}];\n", first, create_index());
    add_field_statements(places);
    p_source += std::format("pixel {} = {};\n", second, has_chance(50) ? first : std::format("change_pixel({}, {})", first, value));
    places.append_range(create_pixel_fields(second + "."));
    add_field_statements(places);

    if (has_chance(50)) {
        p_source += std::format("if ({}) {{ {} = {}; }}\n", create_condition(2), first, has_chance(50) ? second : std::format("change_pixel({}, 3)", second));
    }

    if (has_chance(30)) {
        p_source += std::format("{{ pixel saved = {0}; {0} = {1}; {1} = saved; }}\n", first, second);
    }

    p_source += std::format("list_pixel[{}] = {};\n", create_index(), has_chance(50) ? first : second);
    p_variables.append_range(places);
}

void random_program::add_macro_attribute() {
    if (has_chance(30)) {
        p_source += "@macro ";
    }
}

void random_program::add_small_function(const size_t number) {
    const auto counts = get_visible_counts();
    function made = {.name = std::format("small_{}", number), .result = choose_kind()};
    std::string parameters;

    for (size_t index = 0; index < 1 + get_below(3); ++index) {
        const auto kind = choose_kind();
        const auto name = create_name("s");
        parameters += std::format("{}{} {}", index > 0 ? ", " : "", type_names[static_cast<size_t>(kind)], name);
        made.parameters.push_back({.kind = kind});
        p_variables.push_back({.place = name, .kind = kind});
    }

    add_macro_attribute();
    p_source += std::format("func {}({}) -> {} {{ return {}; }}\n", made.name, parameters, type_names[static_cast<size_t>(made.result)], create_result(made.result));
    restore(counts);
    p_functions.push_back(std::move(made));
}

void random_program::add_function(const function &made) {
    const auto counts = get_visible_counts();
    std::string parameters;
    p_result = made.result;

    for (const auto &[kind, is_reference] : made.parameters) {
        const auto name = create_name("b");
        parameters += std::format("{}{}{} {}", parameters.empty() ? "" : ", ", is_reference ? "ref " : "", type_names[static_cast<size_t>(kind)], name);
        p_variables.push_back({.place = name, .kind = kind});
    }

    //a macro cannot be in a circle
    if (!p_has_circles) {
        add_macro_attribute();
    }

    p_source += std::format("func {}({}) -> {} {{\n", made.name, parameters, type_names[static_cast<size_t>(made.result)]);
    p_source += std::format("if (calls_left <= 0) {{ return {}; }}\ncalls_left -= 1;\n", create_literal(made.result));

    for (size_t index = 0; index < 3 + get_below(6); ++index) {
        add_statement(maximum_block_depth);
    }

    p_source += std::format("return {};\n}}\n", create_result(made.result));
    restore(counts);
}

void random_program::add_module_variables() {
    for (size_t index = 0; index < p_value_kind_count; ++index) {
        const auto kind = static_cast<value_kind>(index);
        const auto name = std::format("module_{}", type_names[index]);
        p_source += std::format("{} {} = {};\n", type_names[index], name, create_literal(kind));
        p_variables.push_back({.place = name, .kind = kind});
        p_source += std::format("{0}[{1}] list_{0} = {{ {2}, {3}, {4}, {5} }};\n", type_names[index], array_length, create_literal(kind), create_literal(kind), create_literal(kind), create_literal(kind));
        p_arrays.push_back({.place = std::format("list_{}", type_names[index]), .element = kind});
    }

    p_source += "i64[4] module_list = { 1, -2, 3, 400 };\npoint module_point;\n";
    p_arrays.push_back({.place = "module_list", .element = value_kind::i64});
    add_point("module_point");
    p_source += std::format("pixel[{}] list_pixel;\n", array_length);

    for (size_t index = 0; index < array_length; ++index) {
        p_variables.append_range(create_pixel_fields(std::format("list_pixel[{}].", index)));
    }
}

void random_program::add_main() {
    const auto counts = get_visible_counts();
    p_source += "func run() -> i32 {\n";
    p_result = value_kind::i32;

    for (size_t index = 0; index < 8 + get_below(12); ++index) {
        add_statement(maximum_block_depth);
    }

    p_source += "return 0;\n}\nfunc main() {\nrecord(i64(run()));\n";
    restore(counts);

    //everything that is left behind must be the same as well
    for (const auto &variable : p_variables) {
        //the optimizer can remove a variable that nothing reads
        if (has_chance(70)) {
            add_record(variable.kind, variable.place);
        }
    }

    p_source += has_chance(70) ? "record(sum_list(module_list));\n" : "";
    p_source += has_chance(70) ? "record(module_point.get_sum());\n" : "";
    p_source += "}\n";
}

std::string random_program::create(const uint64_t seed) {
    random_program program(seed);
    program.p_source = common;
    program.add_pixel_definitions();
    program.add_module_variables();
    program.p_has_circles = program.has_chance(40);

    for (size_t number = 0; number < 3; ++number) {
        program.add_dense_function(number);
    }

    const size_t small_function_count = 1 + program.get_below(4);

    for (size_t number = 0; number < small_function_count; ++number) {
        program.add_small_function(number);
    }

    std::vector<function> functions(1 + program.get_below(4));

    for (size_t number = 0; number < functions.size(); ++number) {
        auto &made = functions[number];
        made = {.name = std::format("large_{}", number), .result = program.choose_kind()};

        for (size_t count = program.get_below(4); count > 0; --count) {
            made.parameters.push_back({.kind = program.choose_kind(), .is_reference = program.has_chance(30)});
        }
    }

    if (program.p_has_circles) {
        program.p_functions.append_range(functions);
    }

    for (const auto &made : functions) {
        program.add_function(made);

        if (!program.p_has_circles) {
            program.p_functions.push_back(made);
        }
    }

    program.add_main();

    return std::move(program.p_source);
}
