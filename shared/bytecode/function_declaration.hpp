//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_DECLARATION_HPP
#define SHADE_FUNCTION_DECLARATION_HPP

#include <string>
#include <vector>

#include <shared/spelling.hpp>

namespace shade {
    /// A function as the host sees it. The types are texts as in the source, such as `const ref string`. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    struct function_declaration {
        /// Such as `game::draw`.
        std::string path{};
        std::vector<std::string> parameter_types{};
        /// Empty if the function returns nothing.
        std::string return_type{};

        bool operator==(const function_declaration &) const = default;

        /// Whether both are the same function. The return type plays no part in overloading.
        [[nodiscard]] bool is_same_function(const function_declaration &other) const {
            return path == other.path && parameter_types == other.parameter_types;
        }

        /// The path with the types of the parameters, such as `game::draw(i32, i32)`.
        [[nodiscard]] std::string get_text() const {
            std::string text = path;
            text += spelling::functions::begin_arguments;

            for (const auto &type : parameter_types) {
                if (&type != &parameter_types.front()) {
                    text += spelling::functions::func_argument_separator;
                    text += ' ';
                }

                text += type;
            }

            text += spelling::functions::end_arguments;

            return text;
        }
    };
} // shade

#endif //SHADE_FUNCTION_DECLARATION_HPP
