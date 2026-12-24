//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_DECLARATION_HPP
#define SHADE_HOST_DECLARATION_HPP

#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "host_type.hpp"
#include "host_type_description.hpp"

namespace shade {
    /// The declaration of a function of C++, before the paths of its types in Shade are known.
    struct host_declaration {
        std::string path{};
        std::vector<host_type_description> parameters{};
        /// Empty if the function returns nothing.
        std::optional<host_type_description> result{};

        /// Whether both are the same function. The return type plays no part in overloading.
        [[nodiscard]] bool is_same_function(const host_declaration &other) const {
            return path == other.path && parameters == other.parameters;
        }

        template <typename type>
        static host_type_description describe_parameter() {
            auto description = host_type<type>::describe();

            //the caller does not notice whether the function can change its own copy
            if (description.is_value()) {
                description.is_const = false;
            }

            return description;
        }

        /// Fails while the host is compiled if a type does not exist in Shade.
        template <typename return_type, typename... parameter_types>
        static host_declaration create(const std::string_view path) {
            static_assert((host_type<parameter_types>::can_be_passed && ...), "The type of a parameter does not exist in Shade. Use a type such as int32_t, double, shade::reference, a struct that is trivially copyable, or a shade::value for a struct or std::array that must be released.");

            host_declaration declaration{.path = std::string(path), .parameters = {describe_parameter<parameter_types>()...}};

            if constexpr (!std::is_void_v<return_type>) {
                static_assert(host_type<return_type>::can_be_passed, "The return type does not exist in Shade. Use a type such as int32_t, double, shade::reference, a struct that is trivially copyable, or a shade::value for a struct or std::array that must be released.");
                declaration.result = host_type<return_type>::describe();
            }

            return declaration;
        }
    };
} // shade

#endif //SHADE_HOST_DECLARATION_HPP
