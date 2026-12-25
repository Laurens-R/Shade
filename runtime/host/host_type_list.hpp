//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_TYPE_LIST_HPP
#define SHADE_HOST_TYPE_LIST_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <typeindex>
#include <vector>

#include <shared/bytecode/function_declaration.hpp>
#include <shared/bytecode/struct_description.hpp>

#include "../load_error.hpp"
#include "host_declaration.hpp"
#include "host_enum.hpp"
#include "host_struct.hpp"
#include "host_type_description.hpp"

namespace shade {
    struct bytecode_program;

    /// All structs and enums that the host has registered, and the comparison with a program. See /docs/runtime/external-functions.md#registering.
    class host_type_list {
        private:
            std::vector<host_struct> p_structs;
            std::vector<host_enum> p_enums;
            bool p_is_closed = false;

            /// Throws a `std::logic_error` if the host has registered the path or the type before.
            void check_is_new(std::string_view path, std::type_index type) const;

            /// The path in Shade. Empty if the type is not registered.
            [[nodiscard]] std::string_view find_path(std::type_index type) const;

            /// Whether the value itself, or something that it owns, must be released.
            [[nodiscard]] bool must_be_released(const host_type_description &type) const;

            /// Whether this type is a `shade::value` if it must be, without the types in a function type.
            [[nodiscard]] bool has_correct_owner(const host_type_description &type) const;
            /// What is wrong with each type that is passed as a value, also in a function type. Empty if all are correct.
            [[nodiscard]] std::vector<std::string> describe_release_errors(const host_type_description &type) const;

            /// Adds the struct or enum that is not registered, or all of them in a function type, each one once.
            void add_missing_types(const host_type_description &type, std::vector<std::type_index> &missing) const;

            /// The name without the modifiers and the array parts, such as `func(i32) -> bool`.
            [[nodiscard]] std::string get_base_name(const host_type_description &type) const;

            void compare_struct(const host_struct &host, const struct_description &program, std::vector<load_error> &errors) const;

        public:
            /// Returns the number of the struct, for `add_field`.
            size_t add_struct(host_struct type);
            /// Throws a `std::logic_error` if the list is closed, or if the struct has the field already.
            void add_field(size_t struct_number, host_field field);
            void add_enum(host_enum type);

            /// Stores what the program has for each type. No field can be added afterwards.
            void close(const bytecode_program &program);

            /// The struct of the program for this type, also if it is different. Returns nullptr if there is none.
            [[nodiscard]] const struct_description *find_struct(std::type_index type) const;
            [[nodiscard]] std::optional<int64_t> find_enum_zero_value(std::type_index type) const;

            /// Whether a struct or fixed array that is passed as a value is a `shade::value` if it must be released, and only then. Also for what is passed to or by a function value.
            [[nodiscard]] bool is_released_correctly(const host_type_description &type) const;
            /// The same for all types of the declaration. Returns an error for each type that is not correct.
            [[nodiscard]] std::vector<load_error> find_release_errors(const host_declaration &declaration) const;

            /// The type as Shade writes it. A type that is not registered has its name in C++.
            [[nodiscard]] std::string get_name(const host_type_description &type) const;
            /// The name of a function type without the modifiers of a value, such as `func(i32) -> i32`.
            [[nodiscard]] std::string get_function_type_name(const host_type_description &type) const;
            [[nodiscard]] function_declaration create_declaration(const host_declaration &declaration) const;

            /// The structs and enums in the type that are not registered. A function type can have several.
            [[nodiscard]] std::vector<std::type_index> find_missing_types(const host_type_description &type) const;
            /// The same for all types of the declaration.
            [[nodiscard]] std::vector<std::type_index> find_missing_types(const host_declaration &declaration) const;

            /// Returns all differences with the program.
            [[nodiscard]] std::vector<load_error> find_errors(const bytecode_program &program) const;
    };
} // shade

#endif //SHADE_HOST_TYPE_LIST_HPP
