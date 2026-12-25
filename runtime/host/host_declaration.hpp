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

        /// Fails while the host is compiled if a type does not exist in Shade.
        template <typename return_type, typename... parameter_types>
        static host_declaration create(const std::string_view path) {
            static_assert(!(refers_to_function<parameter_types> || ...), "The type of a parameter refers to a function value, which does not exist in Shade. Use the shade::function or shade::owned_function itself.");
            static_assert((host_type<parameter_types>::can_be_passed && ...), "The type of a parameter does not exist in Shade. Use a type such as int32_t, double, shade::reference, shade::function, a struct that is trivially copyable, or a shade::value for a struct or std::array that must be released.");

            host_declaration declaration{.path = std::string(path), .parameters = {host_type<parameter_types>::describe().get_as_passed()...}};

            if constexpr (!std::is_void_v<return_type>) {
                using result_type = std::remove_const_t<return_type>;
                static_assert(!refers_to_function<result_type>, "The return type refers to a function value, which does not exist in Shade. Use the shade::function or shade::owned_function itself.");
                static_assert(host_type<result_type>::can_be_passed, "The return type does not exist in Shade. Use a type such as int32_t, double, shade::reference, shade::function, a struct that is trivially copyable, or a shade::value for a struct or std::array that must be released.");
                declaration.result = host_type<result_type>::describe().get_as_passed();
            }

            return declaration;
        }
    };
} // shade

#endif //SHADE_HOST_DECLARATION_HPP
