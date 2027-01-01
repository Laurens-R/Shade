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
#include "attributes/attribute_context.hpp"
#include "attributes/attribute_properties.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    struct module_definition;
    struct type_definition;

    /// The attributes before a declaration. It handles all of them in the same way: the rules of one attribute are in its own class, see `all_attributes`. See /docs/compiler/parser/attributes.md.
    class attribute_parser {
        private:
            /// What is wrong with an attribute itself, without its arguments. Empty if nothing is. The properties are nullptr if it does not exist.
            static std::optional<cstring> find_error(const attribute_context &context, const attribute_properties *properties);

            /// Parses one argument, and adds it to the attribute, also if it has an error. The properties are nullptr if the attribute itself has an error, so that it is not certain which arguments are meant.
            static void parse_argument(const attribute_context &context, const token_part &part, const attribute_properties *properties, const code_host &host);

            /// Reports the required arguments that are missing.
            static void check_missing_arguments(const attribute_context &context, const attribute_properties &properties);

        public:
            /// Creates the attributes with their names, and reports what is wrong with them or with the declaration that they are before.
            static std::vector<attribute_instance> parse_names(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, const attribute_declaration &declaration, compile_context &context);

            /// Parses the type between the parentheses of each attribute of a struct that needs one, and lets the attribute complete the struct with it. The fields must be known.
            static void complete_struct(const std::vector<language_token> &tokens, type_definition &type, compile_context &context);

            /// Lets each attribute of a struct check its methods. The signatures of all functions must be known.
            static void check_methods(type_definition &type, compile_context &context);

            /// Adds the arguments to the attributes that `parse_names` has created. The constants of all modules must be known before this.
            static void parse_arguments(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, std::vector<attribute_instance> &attributes, module_definition &module, const attribute_declaration &declaration, compile_context &context);

            /// Reports attributes that are not before a declaration.
            static void report_wrong_place(const std::vector<language_token> &tokens, std::span<const parsed_ranges> ranges, compile_context &context);
    };
} // shade

#endif //SHADE_ATTRIBUTE_PARSER_HPP
