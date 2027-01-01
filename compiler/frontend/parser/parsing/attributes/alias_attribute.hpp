//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ALIAS_ATTRIBUTE_HPP
#define SHADE_ALIAS_ATTRIBUTE_HPP

#include <array>
#include <vector>

#include "../../../compile_context.hpp"
#include "../../../lang/spelling.hpp"
#include "../../../lexer/language_token.hpp"
#include "../../../meta/attribute_instance.hpp"
#include "../../../meta/attribute_kind.hpp"

#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    struct type_definition;
    struct type_expression;

    /// `@alias(type)`: the fields of the struct are names for the elements of a built-in type. See /docs/compiler/parser/aliases.md.
    class alias_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::struct_type};

            /// Each field has the type of the elements, and nothing that only protects the name.
            static void check_fields(const std::vector<language_token> &tokens, const type_definition &type, compile_context &context);

            /// Sets the original type of a struct or an instance, and checks the fields. An instance only checks the rules that depend on a generic parameter, because the template has the others.
            static void set_original_type(const std::vector<language_token> &tokens, const type_expression &original_type, bool is_count_checked, type_definition &type, compile_context &context);

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::alias, .name = spelling::attributes::alias, .targets = p_targets, .needs_type = true};

            /// Sets the original type of the struct, and checks the fields. Without the original type, it stays an ordinary struct. The number of fields is not checked if one was left out because of an error.
            static void complete_struct(const std::vector<language_token> &tokens, const attribute_instance &attribute, type_definition &type, compile_context &context);

            /// The same for an instance of a generic alias. The arguments have been filled in, in the type and the fields.
            static void complete_instance(const std::vector<language_token> &tokens, const type_expression &original_type, type_definition &instance, compile_context &context);

            /// There is no destructor, and no constructor that looks the same as a conversion. The signatures of all functions must be known.
            static void check_methods(type_definition &type, compile_context &context);
    };
} // shade

#endif //SHADE_ALIAS_ATTRIBUTE_HPP
