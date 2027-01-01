//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_OBJECT_CREATOR_HPP
#define SHADE_OBJECT_CREATOR_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

#include "../owned_array.hpp"
#include "../owned_reference.hpp"
#include "../runtime_string.hpp"
#include "../value.hpp"
#include "host_type.hpp"
#include "host_type_description.hpp"

namespace shade {
    class runtime;
    struct struct_description;

    /// Creates objects and arrays in the memory of a program, and values without a block. See /docs/runtime/external-functions.md#creating-and-releasing.
    class object_creator {
        private:
            runtime &p_owner;

            friend class function_creator;

            /// The number of bytes that a value takes in Shade, where an empty struct has none.
            template <typename type>
            static constexpr size_t size_in_shade = std::is_empty_v<type> ? 0 : sizeof(type);

            /// Whether the values are those of a struct in Shade, and not one of the types that Shade has itself.
            template <typename type>
            static constexpr bool is_struct = std::is_base_of_v<memory_host_type<type>, host_type<type>> && !is_array<type>;

            /// Null if there is no memory left.
            [[nodiscard]] void *allocate(uint64_t size) const;
            /// Throws a `runtime_error` if there is no memory left.
            [[nodiscard]] void *allocate_array(uint64_t length, uint64_t element_size) const;

            [[noreturn]] static void fail_without_memory();

            /// Throws a `std::logic_error` if the type is not registered.
            [[nodiscard]] const struct_description &get_struct(std::type_index type) const;
            [[nodiscard]] int64_t get_enum_zero_value(std::type_index type) const;

            /// Throws a `std::logic_error` if the host could not release the struct afterwards, because a release build has removed what that needs.
            void check_release(const struct_description &description) const;
            /// The same for the elements of an array. A type that is not registered needs no release.
            void check_element_release(std::type_index type) const;

            /// Throws a `std::logic_error` if the struct has no zero value, or if a release build has removed what the host needs for it.
            void check_zero_value(std::type_index type) const;
            void write_zero_value(std::type_index type, void *address) const;

            /// The function of the constructor with these parameters. Throws a `std::logic_error` if there is none, or more than one, or if a release build has removed it.
            [[nodiscard]] function_number find_constructor(const struct_description &description, const std::vector<host_type_description> &parameters) const;
            void call(function_number function, std::span<const uint64_t> arguments) const;

            [[nodiscard]] static bool has_constructors(const struct_description &description);

            [[noreturn]] static void fail(std::string_view text, const struct_description &description);

            template <typename type>
            void check_zero_value() const {
                if constexpr (is_array<type>) {
                    check_zero_value<std::remove_const_t<typename type::value_type>>();
                } else if constexpr (is_struct<type>) {
                    check_zero_value(typeid(type));
                }
            }

            template <typename type>
            void check_element_release() const {
                if constexpr (is_array<type>) {
                    check_element_release<std::remove_const_t<typename type::value_type>>();
                } else if constexpr (is_struct<type>) {
                    check_element_release(typeid(type));
                }
            }

            /// Writes the zero value to memory that has no values yet.
            template <typename type>
            void write_zero_values(std::byte *const address, const uint64_t length) const {
                if constexpr (is_array<type>) {
                    write_zero_values<std::remove_const_t<typename type::value_type>>(address, length * std::tuple_size_v<type>);
                } else if constexpr (is_struct<type>) {
                    for (uint64_t index = 0; index < length; ++index) {
                        write_zero_value(typeid(type), address + index * size_in_shade<type>);
                    }
                } else if constexpr (std::is_enum_v<type>) {
                    std::uninitialized_fill_n(reinterpret_cast<type *>(address), length, static_cast<type>(get_enum_zero_value(typeid(type))));
                } else {
                    //every other zero value has only bytes that are 0
                    std::memset(address, 0, length * sizeof(type));
                }
            }

            template <typename... argument_types>
            void call_constructor(const function_number constructor, void *const address, typename host_type<argument_types>::argument &&...arguments) const {
                std::array<uint64_t, 1 + (0 + ... + host_type<argument_types>::place_count)> places = {reinterpret_cast<uint64_t>(address)};
                [[maybe_unused]] size_t place = 1;
                ((host_type<argument_types>::store(&places[place], arguments), place += host_type<argument_types>::place_count), ...);
                call(constructor, places);
            }

            /// Writes a struct to the memory that `get_memory` gives, and returns its address. It only asks for the memory if the arguments fit. Null if there is none. Throws a `runtime_error` if an argument has been moved already.
            template <typename type, typename... argument_types>
            type *write_struct(const auto &get_memory, argument_types &...arguments) const {
                static_assert((host_type<argument_types>::can_be_passed && ...) || (std::is_same_v<argument_types, type> && ...), "The type of an argument does not exist in Shade. Use a type such as int32_t, double or shade::reference.");
                const auto &description = get_struct(typeid(type));
                constexpr bool is_one_value = sizeof...(argument_types) == 1 && (std::is_same_v<argument_types, type> && ...);

                if (!has_constructors(description)) {
                    if constexpr (is_one_value) {
                        check_release(description);
                        type *const address = get_memory();

                        if (address != nullptr) {
                            (host_type<type>::store_at(address, arguments), ...);
                        }

                        return address;
                    } else if constexpr (sizeof...(argument_types) == 0) {
                        check_zero_value(typeid(type));
                        type *const address = get_memory();

                        if (address != nullptr) {
                            write_zero_value(typeid(type), address);
                        }

                        return address;
                    }
                }

                if constexpr ((host_type<argument_types>::can_be_passed && ...)) {
                    const auto constructor = find_constructor(description, {host_type<argument_types>::describe().get_as_passed()...});
                    check_release(description);
                    //nobody would release the arguments that Shade already owns if a later one fails
                    (argument_check<argument_types>::check(arguments), ...);
                    type *const address = get_memory();

                    //without memory, C++ still owns the arguments, and releases them
                    if (address != nullptr) {
                        call_constructor<argument_types...>(constructor, address, typename host_type<argument_types>::argument(arguments)...);
                    }

                    return address;
                } else {
                    fail("has no constructor with these parameters", description);
                }
            }

            /// Moves the elements to an array that has no values yet. Throws a `runtime_error` if one of them has been moved already. The caller then still owns all others.
            template <typename type, size_t length>
            static void move_elements(std::array<type, length> &array, std::array<value<type>, length> &elements) {
                //nobody would release the elements that are already in the array if a later one fails
                for (const auto &element : elements) {
                    element.check();
                }

                auto *const first = reinterpret_cast<std::byte *>(std::addressof(array));

                for (size_t index = 0; index < length; ++index) {
                    host_type<value<type>>::store_at(first + index * sizeof(type), elements[index]);
                }
            }

        public:
            explicit object_creator(runtime &owner) : p_owner(owner) {
            }

            /// Bytes that are not valid UTF-8 are replaced. Throws a `runtime_error` if there is no memory left.
            [[nodiscard]] runtime_string create_string(std::string_view text) const;

            template <typename type, typename... argument_types>
            owned_reference<type> create_object(argument_types... arguments) const {
                static_assert(is_struct<type> && host_type<type>::exists, "Only a struct can be created with `create_object`.");
                auto *const address = write_struct<type, argument_types...>([&] { return static_cast<type *>(allocate(size_in_shade<type>)); }, arguments...);

                return owned_reference<type>(address, address == nullptr ? 0 : size_in_shade<type>);
            }

            template <typename type, typename... argument_types>
            value<type> create_value(argument_types... arguments) const {
                static_assert((is_struct<type> || is_array<type>) && host_type<type>::exists, "Only a struct or a std::array can be created with `create_value`.");
                value<type> result;

                if constexpr (is_array<type> && sizeof...(argument_types) > 0) {
                    using elements = std::array<value<typename type::value_type>, std::tuple_size_v<type>>;
                    static_assert(sizeof...(argument_types) == 1 && (std::is_same_v<argument_types, elements> && ...), "The elements of a std::array must be given as one std::array with a shade::value for each element.");
                    (move_elements(result.p_value, arguments), ...);
                } else if constexpr (is_array<type>) {
                    check_zero_value<type>();
                    write_zero_values<type>(reinterpret_cast<std::byte *>(std::addressof(result.p_value)), 1);
                } else {
                    write_struct<type, argument_types...>([&] { return std::addressof(result.p_value); }, arguments...);
                }

                //if the constructor ends the program, there is nothing to release
                result.p_owner = &p_owner;

                return result;
            }

            template <typename type>
            owned_array<type> create_array(const size_t length) const {
                static_assert(!std::is_const_v<type> && host_type<owned_array<type>>::exists, "The type of the elements does not exist in Shade.");
                check_zero_value<type>();
                auto *const address = static_cast<std::byte *>(allocate_array(length, sizeof(type)));
                write_zero_values<type>(address, length);

                return owned_array<type>(reinterpret_cast<type *>(address), length);
            }

            template <typename type>
            owned_array<type> create_array(std::vector<type> elements) const {
                static_assert(!std::is_const_v<type> && host_type<owned_array<type>>::exists, "The type of the elements does not exist in Shade.");
                check_element_release<type>();
                auto *const first = static_cast<type *>(allocate_array(elements.size(), sizeof(type)));

                for (size_t index = 0; index < elements.size(); ++index) {
                    new (first + index) type(std::move(elements[index]));
                }

                return owned_array<type>(first, elements.size());
            }

    };
} // shade

#endif //SHADE_OBJECT_CREATOR_HPP
