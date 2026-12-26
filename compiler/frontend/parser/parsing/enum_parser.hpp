//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_ENUM_PARSER_HPP
#define SHADE_ENUM_PARSER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_definition.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    /// The integer type, names and values of an enum. See /docs/compiler/parser/enums.md.
    class enum_parser {
        private:
            /// Parses the value after the `=` of a name, as a value of the integer type of the enum. The operator follows the name. Returns nothing after logging an error.
            static std::optional<uint64_t> parse_value(const std::vector<language_token> &tokens, const token_part &value_part, size_t name_index, declaration_scope &scope, const type_definition &type, compile_context &context);

            /// Adds a name with its value. The previous value is that of the name before it, and is empty for the first name. Returns the value of the name, or the previous value if the name is left out.
            static std::optional<uint64_t> parse_entry(const std::vector<language_token> &tokens, const token_part &part, declaration_scope &scope, std::optional<uint64_t> previous_value, type_definition &type, compile_context &context);

            static void parse_entries(const std::vector<language_token> &tokens, type_definition &type, compile_context &context);

        public:
            static constexpr std::string_view depends_on_itself_message = "The value of this name depends on itself.";

            static constexpr std::string_view own_name_message = "The names of an enum cannot be used in its own values.";

            /// Reads the integer type of an enum when it is registered. A type that is not an integer type is logged, and the enum keeps `i32`.
            static void parse_integer_type(const std::vector<language_token> &tokens, const parsed_ranges &ranges, type_definition &type, compile_context &context);

            /// Adds the names and values to the enum, if that has not been done yet. All types and the generic parameters of the structs must be known before this.
            /// Returns false if they are being parsed at this moment.
            static bool complete_entries(const std::vector<language_token> &tokens, type_definition &type, compile_context &context);
    };
} // shade

#endif //SHADE_ENUM_PARSER_HPP
