//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_RANDOM_PROGRAM_HPP
#define SHADE_RANDOM_PROGRAM_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <random>
#include <string>
#include <string_view>
#include <vector>

/// Makes a program without compile errors from a number. The same number always gives the same program, on every platform. The program tells the host what it calculates with `record`, `record_number` and `record_text`, and always ends. Now and then it ends with a runtime error.
class random_program {
    private:
        enum class value_kind : uint8_t {
            i8,
            i16,
            i32,
            i64,
            u8,
            u16,
            u32,
            u64,
            f32,
            f64,
            boolean,
            text
        };

        static constexpr size_t p_value_kind_count = static_cast<size_t>(value_kind::text) + 1;

        /// Something with one value that the code can use at this moment, such as `a` or `p.x`.
        struct variable {
            std::string place;
            value_kind kind = value_kind::i32;
            /// A variable that a loop needs to end is never changed.
            bool can_change = true;
        };

        struct field {
            std::string_view name;
            value_kind kind = value_kind::i32;
        };

        static constexpr std::array p_pixel_fields = {
            field{.name = "red", .kind = value_kind::i32},
            field{.name = "green", .kind = value_kind::u8},
            field{.name = "blue", .kind = value_kind::i64},
            field{.name = "alpha", .kind = value_kind::f64}
        };

        /// Each array has the same number of elements, so that an index can be kept within its bounds.
        struct array_variable {
            std::string place;
            value_kind element = value_kind::i32;
        };

        struct parameter {
            value_kind kind = value_kind::i32;
            bool is_reference = false;
        };

        struct function {
            std::string name;
            std::vector<parameter> parameters;
            value_kind result = value_kind::i32;
        };

        /// How much could be used before a block, because its own variables disappear at the end.
        struct visible_counts {
            size_t variables = 0;
            size_t arrays = 0;
            size_t points = 0;
            size_t objects = 0;
            size_t functions = 0;
        };

        /// A function that gets several references to values of one kind, which can all be the same place.
        struct dense_function {
            std::string name;
            value_kind kind = value_kind::i32;
        };

        std::mt19937_64 p_random;
        std::string p_source;
        std::vector<variable> p_variables;
        std::vector<array_variable> p_arrays;
        std::vector<std::string> p_points;
        std::vector<std::string> p_objects;
        std::vector<function> p_functions;
        std::vector<dense_function> p_dense_functions;
        size_t p_name_count = 0;
        size_t p_loop_depth = 0;
        /// What `return` gives in the function that is being made.
        value_kind p_result = value_kind::i32;
        /// Whether the function can call itself, or one that calls it again.
        bool p_has_circles = false;

        explicit random_program(uint64_t seed);

        size_t get_below(size_t end);

        bool has_chance(size_t percentage);

        std::string choose(std::initializer_list<std::string_view> texts);

        std::string create_name(std::string_view start);

        value_kind choose_kind();

        value_kind choose_integer_kind();

        [[nodiscard]] visible_counts get_visible_counts() const;

        void restore(const visible_counts &counts);

        void add_point(const std::string &name);

        std::string create_literal(value_kind kind);

        std::string create_index();

        /// The places with this kind that can be changed, or an empty text if there are none.
        std::string choose_place(value_kind kind);

        std::string choose_readable_place(value_kind kind);

        std::string create_call(const function &called, size_t depth);

        std::string create_function_call(value_kind kind, size_t depth);

        std::string create_integer(value_kind kind, size_t depth);

        std::string create_float(value_kind kind, size_t depth);

        std::string create_condition(size_t depth);

        std::string create_text(size_t depth);

        /// A value that the compiler cannot calculate, because an overflow would otherwise be a compile error.
        std::string create_value(value_kind kind, size_t depth);

        std::string create_value_or_literal(value_kind kind, size_t depth);

        /// The value that a function gives.
        std::string create_result(value_kind kind);

        void add_record(value_kind kind, const std::string &value);

        void add_variable();

        void add_array();

        void add_point_variable();

        void add_reference();

        void add_object();

        void add_lambda();

        void add_assignment();

        void add_if(size_t depth);

        void add_loop(size_t depth);

        void add_loop_over_array(size_t depth);

        /// Two loops inside each other over a few small arrays, in one of both orders. The counters, limits and steps differ, and an index can be out of bounds.
        void add_loops_over_grid();

        void add_jump();

        void add_statement(size_t depth);

        void add_block(size_t depth);

        std::string create_simple_value(value_kind kind, const std::vector<std::string> &places);

        /// Statements without calls that use the same few places again and again. That is where the optimizer changes the most.
        void add_simple_statements(value_kind kind, const std::vector<std::string> &places);

        /// Makes its own variables with values that are known during compilation.
        void add_dense_code();

        void add_call_of_dense_function();

        /// Makes the function that follows a macro, or not.
        void add_macro_attribute();

        void add_small_function(size_t number);

        void add_dense_function(size_t number);

        /// The fields of a `pixel` with this in front of their names, such as `a.`
        static std::vector<variable> create_pixel_fields(const std::string &start);

        /// Assigns a few of the places again and again, sometimes with a check, a call or an `if` in between. The places can have different kinds.
        void add_field_statements(const std::vector<variable> &places);

        /// The struct `pixel`, with a constructor that assigns some of its fields, a function that changes two of them, which can be the same one, and one that gets and gives a copy.
        void add_pixel_definitions();

        /// Makes a `pixel` as a variable, as an element of an array or with `new`, or changes two elements.
        void add_pixel();

        /// Makes two variables that are copied from and to each other and an array.
        void add_copied_pixels(const std::string &value);

        void add_function(const function &made);

        void add_module_variables();

        void add_main();

    public:
        static std::string create(uint64_t seed);
};

#endif //SHADE_RANDOM_PROGRAM_HPP
