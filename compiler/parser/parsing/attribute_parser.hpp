//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#ifndef SHADE_ATTRIBUTE_PARSER_HPP
#define SHADE_ATTRIBUTE_PARSER_HPP

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/attribute_instance.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    struct function_definition;
    struct known_attribute;
    struct module_definition;

    /// The attributes before a declaration, and the rules for external functions that follow from them. See /docs/compiler/parser/attributes.md.
    class attribute_parser {
        private:
            /// What is wrong with an attribute itself, without its arguments. Empty if nothing is. The function is the one that is declared, or nullptr for every other declaration.
            static std::optional<cstring> find_error(const std::vector<attribute_instance> &attributes, size_t attribute_index, const function_definition *function);

            /// What is wrong if an earlier attribute with the same name is for the same platform. Empty if there is none, or if one of the platforms is not certain.
            static std::optional<cstring> find_repeated_platform(const std::vector<attribute_instance> &attributes, size_t attribute_index);

            /// The first attribute of a function that makes it an external function. Returns nullptr if there is none.
            static const known_attribute *find_external_attribute(const function_definition &function);

            /// Parses one argument, and adds it to the attribute, also if it has an error. The known attribute is nullptr if the attribute itself has an error, so that it is not certain which arguments are meant.
            static void parse_argument(const std::vector<language_token> &tokens, const token_part &part, const known_attribute *known, attribute_instance &attribute, const code_host &host, compile_context &context);

            /// Reports the required arguments that are missing, and fills in the name of the function.
            static void complete_arguments(const language_token &name_token, const known_attribute &known, attribute_instance &attribute, const function_definition &function, compile_context &context);

        public:
            /// Creates the attributes with their names, and reports what is wrong with them. The function is the one that is declared, or nullptr for every other declaration.
            static std::vector<attribute_instance> parse_names(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, const function_definition *function, compile_context &context);

            /// Adds the arguments to the attributes that `parse_names` has created. The constants of all modules must be known before this.
            static void parse_arguments(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, std::vector<attribute_instance> &attributes, module_definition &module, const function_definition *function, compile_context &context);

            /// Reports attributes that are not before a declaration.
            static void report_wrong_place(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, compile_context &context);

            /// Checks whether the declaration of a function in a module fits its attributes: whether it needs a body, and whether it needs a `ref`.
            static void check_function(const std::vector<language_token> &tokens, const parsed_ranges &ranges, const function_definition &function, compile_context &context);

            /// Whether the function has the attribute for a C library, also if it is wrong or if the function has a body.
            static bool has_c_attribute(const function_definition &function);

            /// Whether the function is implemented in a C library, so that only the types of C can be used.
            static bool is_implemented_in_c(const function_definition &function);
    };
} // shade

#endif //SHADE_ATTRIBUTE_PARSER_HPP
