//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_TYPE_HPP
#define SHADE_HOST_TYPE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include <shared/spelling.hpp>
#include <shared/utils/unicode.hpp>

#include "../array.hpp"
#include "../owned_array.hpp"
#include "../owned_reference.hpp"
#include "../reference.hpp"
#include "../runtime_string.hpp"
#include "../value.hpp"
#include "host_array_type.hpp"
#include "host_type_description.hpp"

namespace shade {
    template <typename type>
    class function;
    template <typename type>
    class owned_function;
    class runtime;

    /// The type in Shade for a type of C++. Only the types with a specialization can be exchanged. See /docs/runtime/host-interface.md#types.
    /// A type that `exists` can be a field, an element, or behind an address. One that `can_be_passed` can be a parameter or a result. One that `can_be_constant` can have a `const` in front of it as a part of another type.
    template <typename type>
    struct host_type {
        static constexpr bool exists = false;
        static constexpr bool can_be_passed = false;
        static constexpr bool can_be_constant = false;
        static constexpr bool has_owner = false;
    };

    template <typename type>
    constexpr bool is_array = false;

    template <typename type, size_t length>
    constexpr bool is_array<std::array<type, length>> = true;

    /// Whether a `ref` can refer to it: a number, `bool`, enum, `string` or struct. Shade has no reference to a type that is an address itself, or to an array as a whole.
    template <typename type>
    constexpr bool can_have_reference = !is_array<type> && !std::is_pointer_v<type>;

    template <typename type>
    constexpr bool can_have_reference<reference<type>> = false;

    template <typename type>
    constexpr bool can_have_reference<owned_reference<type>> = false;

    template <typename type>
    constexpr bool can_have_reference<array<type>> = false;

    template <typename type>
    constexpr bool can_have_reference<owned_array<type>> = false;

    template <typename type>
    constexpr bool can_have_reference<function<type>> = false;

    template <typename type>
    constexpr bool can_have_reference<owned_function<type>> = false;

    template <typename type>
    constexpr bool is_function = false;

    template <typename type>
    constexpr bool is_function<function<type>> = true;

    template <typename type>
    constexpr bool is_function<owned_function<type>> = true;

    /// Whether it is a pointer or reference to a function value. That does not exist in Shade, because a function value is a reference already.
    template <typename type>
    constexpr bool refers_to_function = false;

    template <typename type>
    constexpr bool refers_to_function<type *> = is_function<std::remove_const_t<type>>;

    template <typename type>
    constexpr bool refers_to_function<reference<type>> = is_function<std::remove_const_t<type>>;

    template <typename type>
    constexpr bool refers_to_function<owned_reference<type>> = is_function<std::remove_const_t<type>>;

    /// Whether the result of a callable would be a `shade::reference` to a new value, which only exists during the call. C++ allows that for a constant reference.
    template <typename result, typename returned>
    constexpr bool refers_to_new_value = false;

    template <typename type, typename returned>
    constexpr bool refers_to_new_value<reference<type>, returned> = [] {
        if constexpr (std::is_same_v<std::remove_cvref_t<returned>, std::nullptr_t> || !std::is_convertible_v<returned, type &>) {
            return false;
        } else {
            //a reference to another type, such as `int` for a `const double`, is converted to a new value as well
            return !std::is_reference_v<returned> || !std::is_convertible_v<std::remove_reference_t<returned> *, type *>;
        }
    }();

    /// Whether the type can be behind an address or in an array. `const` holds for everything behind it in Shade, so the host cannot have a constant address of something that it can change.
    template <typename type>
    constexpr bool is_part = host_type<type>::exists;

    template <typename type>
    constexpr bool is_part<const type> = host_type<type>::exists && host_type<type>::can_be_constant;

    /// Whether the host still has a value to give to Shade. Only a `shade::value` can have lost it.
    template <typename type>
    struct argument_check {
        static void check(const type &) {
        }
    };

    template <typename type>
    struct argument_check<value<type>> {
        static void check(const value<type> &argument) {
            argument.check();
        }
    };

    /// A type that is stored in the same way in both languages, in registers.
    template <typename type>
    struct register_host_type {
        static constexpr bool exists = true;
        static constexpr bool can_be_passed = true;
        static constexpr bool can_be_constant = true;
        /// Whether something that it contains has it as its owner. Such a type cannot be lent.
        static constexpr bool has_owner = false;
        static constexpr bool is_in_memory = false;
        /// The number of places in the memory for the arguments.
        static constexpr size_t place_count = sizeof(type) > sizeof(uint64_t) ? 2 : 1;
        /// What must exist while Shade uses the argument.
        using argument = type &;

        static type load(const uint64_t *memory, runtime &) {
            type value;
            //only the first bytes count, because both platforms store the lowest ones first
            std::memcpy(&value, memory, sizeof(type));

            return value;
        }

        static void store(uint64_t *memory, const type &value) {
            std::memcpy(memory, &value, sizeof(type));
        }
    };

    template <> struct host_type<int8_t> : register_host_type<int8_t> { static host_type_description describe() { return {.name = spelling::types::signed_int_8}; } };
    template <> struct host_type<int16_t> : register_host_type<int16_t> { static host_type_description describe() { return {.name = spelling::types::signed_int_16}; } };
    template <> struct host_type<int32_t> : register_host_type<int32_t> { static host_type_description describe() { return {.name = spelling::types::signed_int_32}; } };
    template <> struct host_type<int64_t> : register_host_type<int64_t> { static host_type_description describe() { return {.name = spelling::types::signed_int_64}; } };
    template <> struct host_type<uint8_t> : register_host_type<uint8_t> { static host_type_description describe() { return {.name = spelling::types::unsigned_int_8}; } };
    template <> struct host_type<uint16_t> : register_host_type<uint16_t> { static host_type_description describe() { return {.name = spelling::types::unsigned_int_16}; } };
    template <> struct host_type<uint32_t> : register_host_type<uint32_t> { static host_type_description describe() { return {.name = spelling::types::unsigned_int_32}; } };
    template <> struct host_type<uint64_t> : register_host_type<uint64_t> { static host_type_description describe() { return {.name = spelling::types::unsigned_int_64}; } };
    template <> struct host_type<float> : register_host_type<float> { static host_type_description describe() { return {.name = spelling::types::float_32}; } };
    template <> struct host_type<double> : register_host_type<double> { static host_type_description describe() { return {.name = spelling::types::float_64}; } };
    template <> struct host_type<bool> : register_host_type<bool> { static host_type_description describe() { return {.name = spelling::types::boolean}; } };

    /// A `char`. Every one that the host passes by itself is checked, but not one inside something else. See /docs/runtime/strings.md#host.
    template <>
    struct host_type<char32_t> : register_host_type<char32_t> {
        static void store(uint64_t *memory, const char32_t value) {
            register_host_type::store(memory, unicode::replace_invalid_code_point(value));
        }

        static host_type_description describe() {
            return {.name = spelling::types::character};
        }
    };

    /// A `string`. Loading and storing moves it. A copy in C++ is counted, so a string is no owner that nothing else can lend.
    template <>
    struct host_type<runtime_string> {
        static constexpr bool exists = true;
        static constexpr bool can_be_passed = true;
        static constexpr bool can_be_constant = true;
        static constexpr bool has_owner = false;
        static constexpr bool is_in_memory = false;
        static constexpr size_t place_count = 2;
        using argument = runtime_string &;

        static runtime_string load(const uint64_t *memory, runtime &) {
            return runtime_string(stored_string{.address = memory[0], .length = memory[1]});
        }

        static void store(uint64_t *memory, runtime_string &value) {
            value.move_to(memory);
        }

        static host_type_description describe() {
            return {.name = host_type_description::string_name};
        }
    };

    static_assert(sizeof(bool) == 1, "A bool must be stored as in Shade.");

    /// An `owned ref`, `owned T[]` or `owned ref func`: an address, and a size, length or second address. Loading and storing moves it.
    template <typename type>
    struct owner_host_type {
        static constexpr bool can_be_constant = false;
        static constexpr bool has_owner = true;
        static constexpr bool is_in_memory = false;
        static constexpr size_t place_count = 2;
        using argument = type &;
    };

    /// A struct or array. Its place has the address of the memory that contains it.
    template <typename type>
    struct memory_host_type {
        //a struct with an owner in it can only be moved, and one with a string can also be copied
        static constexpr bool exists = std::is_standard_layout_v<type> && std::is_move_constructible_v<type>;
        //one that must be released is passed as a `shade::value`, because its destructor in C++ does not know a destructor in Shade
        //it is only constructed and never assigned to, so a constant field that is a struct or function value is possible, which `is_trivially_copyable` of Clang refuses
        static constexpr bool can_be_passed = std::is_trivially_copy_constructible_v<type> && std::is_trivially_move_constructible_v<type> && std::is_trivially_destructible_v<type> && std::is_standard_layout_v<type>;
        static constexpr bool can_be_constant = true;
        static constexpr bool has_owner = false;
        static constexpr bool is_in_memory = true;
        static constexpr size_t place_count = 1;
        /// The type in the memory of Shade.
        using memory_type = type;
        using argument = type &;

        /// Moves the value out of the memory at the address.
        static type load_from(void *const address, runtime &) {
            return std::move(*static_cast<type *>(address));
        }

        static type load(const uint64_t *memory, runtime &owner) {
            return load_from(reinterpret_cast<void *>(*memory), owner);
        }

        /// Stores the address, so the value must exist during the call. The function can change it.
        static void store(uint64_t *memory, type &value) {
            *memory = reinterpret_cast<uint64_t>(&value);
        }

        /// Moves the value to memory of Shade that has no value yet.
        static void store_at(void *const address, type &value) {
            //an empty struct has a byte in C++, but not in Shade
            if constexpr (!std::is_empty_v<type>) {
                new (address) type(std::move(value));
            }
        }
    };

    template <typename type>
        requires std::is_enum_v<type>
    struct host_type<type> : register_host_type<type> {
        static host_type_description describe() {
            return {.type = typeid(type)};
        }
    };

    template <typename type>
        requires std::is_class_v<type>
    struct host_type<type> : memory_host_type<type> {
        static host_type_description describe() {
            return {.type = typeid(type)};
        }
    };

    /// A `ref func`: the call address and the object address. It does not lead to anything that the host can change, so it can always be constant.
    template <typename result, typename... parameters>
    struct host_type<function<result(parameters...)>> : register_host_type<function<result(parameters...)>> {
        static constexpr bool exists = (host_type<parameters>::can_be_passed && ...) && (std::is_void_v<result> || host_type<std::remove_const_t<result>>::can_be_passed);
        static constexpr bool can_be_passed = exists;

        static host_type_description describe() {
            host_type_description description{.is_function = true, .function_parameters = {host_type<parameters>::describe().get_as_passed()...}, .is_ref = true};

            if constexpr (!std::is_void_v<result>) {
                description.function_results.push_back(host_type<std::remove_const_t<result>>::describe().get_as_passed());
            }

            return description;
        }
    };

    /// An `owned ref func`.
    template <typename type>
    struct host_type<owned_function<type>> : owner_host_type<owned_function<type>> {
        static constexpr bool exists = host_type<function<type>>::exists;
        static constexpr bool can_be_passed = exists;

        static owned_function<type> load(const uint64_t *memory, runtime &) {
            return owned_function<type>(memory[0], memory[1]);
        }

        static void store(uint64_t *memory, owned_function<type> &value) {
            value.move_to(memory);
        }

        static host_type_description describe() {
            auto description = host_type<function<type>>::describe();
            description.is_owned = true;

            return description;
        }
    };

    /// A struct or fixed array that must be released. It cannot be a field or an element, because it also has the address of the `runtime`.
    template <typename type>
    struct host_type<value<type>> {
        static constexpr bool exists = false;
        static constexpr bool can_be_passed = std::is_base_of_v<memory_host_type<type>, host_type<type>> && host_type<type>::exists;
        static constexpr bool can_be_constant = false;
        static constexpr bool has_owner = false;
        static constexpr bool is_in_memory = true;
        static constexpr size_t place_count = 1;
        using memory_type = type;
        using argument = value<type> &;

        static value<type> load_from(void *const address, runtime &owner) {
            return value<type>(owner, *static_cast<type *>(address));
        }

        static value<type> load(const uint64_t *memory, runtime &owner) {
            return load_from(reinterpret_cast<void *>(*memory), owner);
        }

        static void store(uint64_t *memory, value<type> &value) {
            host_type<type>::store(memory, value.give_up());
        }

        static void store_at(void *const address, value<type> &argument) {
            value<type>::move_bytes(*static_cast<type *>(address), argument.give_up());
        }

        static host_type_description describe() {
            auto description = host_type<type>::describe();
            description.is_released = true;

            return description;
        }
    };

    template <typename type, size_t length>
        requires (length > 0)
    struct host_type<std::array<type, length>> : memory_host_type<std::array<type, length>> {
        private:
            using element = host_type<std::remove_const_t<type>>;

        public:
            static constexpr bool exists = memory_host_type<std::array<type, length>>::exists && is_part<type> && !std::is_empty_v<type>;
            /// With an owner in it, only a `shade::value` of it can.
            static constexpr bool can_be_passed = exists && element::can_be_passed && memory_host_type<std::array<type, length>>::can_be_passed;
            static constexpr bool can_be_constant = element::can_be_constant;
            static constexpr bool has_owner = element::has_owner;

            static host_type_description describe() {
                return host_array_type::create(element::describe(), {.length = length}, std::is_const_v<type>);
            }
    };

    template <typename type>
    struct host_type<type *> : register_host_type<type *> {
        private:
            using pointee = host_type<std::remove_const_t<type>>;

        public:
            /// `ptr T[n]` is an array of pointers, so there is no pointer to an array. A pointer cannot keep the length of a string.
            static constexpr bool exists = is_part<type> && !std::is_same_v<std::remove_const_t<type>, runtime_string> && (can_have_reference<std::remove_const_t<type>> || std::is_pointer_v<type>);
            static constexpr bool can_be_passed = exists;
            static constexpr bool can_be_constant = std::is_const_v<type>;

            static host_type_description describe() {
                auto description = pointee::describe();
                description.is_const = description.is_const || std::is_const_v<type>;
                description.pointer_count++;

                return description;
            }
    };

    template <typename type>
    struct host_type<reference<type>> : register_host_type<reference<type>> {
        /// `ref T[n]` is an array of references, so there is no reference to an array.
        static constexpr bool exists = is_part<type> && can_have_reference<std::remove_const_t<type>>;
        static constexpr bool can_be_passed = exists;
        static constexpr bool can_be_constant = std::is_const_v<type>;

        static host_type_description describe() {
            auto description = host_type<std::remove_const_t<type>>::describe();
            description.is_const = std::is_const_v<type>;
            description.is_ref = true;

            return description;
        }
    };

    template <typename type>
    struct host_type<owned_reference<type>> : owner_host_type<owned_reference<type>> {
        /// Shade has no `owned const ref`.
        static constexpr bool exists = host_type<reference<type>>::exists && !std::is_const_v<type>;
        static constexpr bool can_be_passed = exists;

        static owned_reference<type> load(const uint64_t *memory, runtime &) {
            return owned_reference<type>(reinterpret_cast<type *>(memory[0]), memory[1]);
        }

        static void store(uint64_t *memory, owned_reference<type> &value) {
            value.move_to(memory);
        }

        static host_type_description describe() {
            auto description = host_type<reference<type>>::describe();
            description.is_owned = true;

            return description;
        }
    };

    template <typename type>
    struct host_type<array<type>> : register_host_type<array<type>> {
        private:
            using element = host_type<std::remove_const_t<type>>;

        public:
            /// Something that owns nothing can only refer to elements without an owner, so an `owned ref T[]` is lent as a `const ref T[]`.
            static constexpr bool exists = is_part<type> && !element::has_owner && !std::is_empty_v<type>;
            static constexpr bool can_be_passed = exists;
            static constexpr bool can_be_constant = std::is_const_v<type>;

            static host_type_description describe() {
                return host_array_type::create(element::describe(), {.is_dynamic = true}, std::is_const_v<type>);
            }
    };

    template <typename type>
    struct host_type<owned_array<type>> : owner_host_type<owned_array<type>> {
        private:
            using element = host_type<std::remove_const_t<type>>;

        public:
            static constexpr bool exists = is_part<type> && !std::is_empty_v<type>;
            static constexpr bool can_be_passed = exists;
            static constexpr bool can_be_constant = std::is_const_v<type>;

            static owned_array<type> load(const uint64_t *memory, runtime &) {
                return owned_array<type>(reinterpret_cast<type *>(memory[0]), memory[1]);
            }

            static void store(uint64_t *memory, owned_array<type> &value) {
                value.move_to(memory);
            }

            static host_type_description describe() {
                return host_array_type::create(element::describe(), {.is_dynamic = true, .is_owned = true}, std::is_const_v<type>);
            }
    };
} // shade

#endif //SHADE_HOST_TYPE_HPP
