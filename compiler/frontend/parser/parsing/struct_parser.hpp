//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#ifndef SHADE_STRUCTPARSER_HPP
#define SHADE_STRUCTPARSER_HPP

#include <string_view>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/parsed_ranges.hpp"

namespace shade {
    class struct_parser {
        private:
            /// Returns false if the field is left out because of an error.
            static bool parse_field(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type);
            /// After an error, a field with a wrong type or default value is still added. One without a valid name, or with the name of another field, is left out. Returns false if that happens.
            static bool parse_fields(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type);
            /// Calculates the final offsets, and checks the size.
            static void finish_layout(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, type_definition &type);
        public:
            static constexpr std::string_view contains_itself_message = "A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.";

            static constexpr std::string_view infinite_default_value_message = "This default value would be infinite, because the values in it need the same default value again.";

            /// Adds the fields to the type, if that has not been done yet. All types and their generic parameters must be known before this.
            /// Returns false if the fields are being parsed at this moment.
            static bool complete_fields(const std::vector<language_token> &tokens, type_definition &type, compile_context &context);

            /// Determines the size of a struct and of everything in it, if that has not been done yet. Returns false if that size is being determined at this moment.
            /// See /docs/compiler/parser/definitions.md#sizes-that-are-needed-early.
            static bool complete_layout(const std::vector<language_token> &tokens, type_definition &type, compile_context &context);

            /// Does the same for the struct that the size of another type depends on, if there is one.
            static bool complete_layout(const std::vector<language_token> &tokens, const type_expression &type, compile_context &context);

            /// Parses the default values that contain a list or a new array, and reports those that need themselves again. The fields and methods of all structs and instances must be known before this.
            static void parse_default_lists(const std::vector<language_token> &tokens, compile_context &context, type_definition &type);
    };
} // shade

#endif //SHADE_STRUCTPARSER_HPP
