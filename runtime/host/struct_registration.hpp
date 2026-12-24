//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STRUCT_REGISTRATION_HPP
#define SHADE_STRUCT_REGISTRATION_HPP

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>

#include "host_type.hpp"
#include "host_type_list.hpp"

namespace shade {
    /// Registers the fields of a struct, as in `add_struct<point>("point").field<&point::x>("x")`. It can only be used before `load`.
    template <typename type>
    class struct_registration {
        private:
            host_type_list &p_types;
            size_t p_number;

            template <typename field_type>
            static size_t get_offset(field_type type::*const member) {
                //only the address of the field is used, and not its value
                alignas(type) const std::array<std::byte, sizeof(type)> memory{};
                const auto &object = *reinterpret_cast<const type *>(memory.data());

                return static_cast<size_t>(reinterpret_cast<const std::byte *>(&(object.*member)) - memory.data());
            }

            template <typename field_type>
            static host_field create_field(field_type type::*const member, const std::string_view name) {
                using value_type = std::remove_const_t<field_type>;
                static_assert(host_type<value_type>::exists, "The type of a field does not exist in Shade. Use a type such as int32_t, double, std::array or shade::reference.");

                return {.name = std::string(name), .type = host_type<value_type>::describe(), .offset = get_offset(member)};
            }

        public:
            explicit struct_registration(host_type_list &types, const size_t number) : p_types(types), p_number(number) {
            }

            /// Throws a `std::logic_error` after `load`, or if the field is registered twice.
            template <auto member>
            struct_registration &field(const std::string_view name) {
                p_types.add_field(p_number, create_field(member, name));

                return *this;
            }
    };
} // shade

#endif //SHADE_STRUCT_REGISTRATION_HPP
