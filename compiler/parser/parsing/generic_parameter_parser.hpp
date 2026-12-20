//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_GENERIC_PARAMETER_PARSER_HPP
#define SHADE_GENERIC_PARAMETER_PARSER_HPP

#include <memory>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_definition.hpp"
#include "../scanning/parsed_ranges.hpp"

namespace shade {
    /// Parses the generic parameters in the declaration of a struct or function, such as `<T, U>`.
    class generic_parameter_parser {
        public:
            using placeholders = std::vector<std::shared_ptr<type_definition>>;

            /// Creates a placeholder for each parameter in the range, which includes the `<` and `>`. All types must be registered before this.
            /// The module path is that of the declaration, to check that the names are not used for a type yet. The surrounding type is the struct of a method, and nullptr otherwise.
            /// The parameters receive the placeholders, without the invalid ones. Returns false if one of the parameters is invalid; the error has then been logged.
            static bool parse(const std::vector<language_token> &tokens, const parsed_range &range, compile_context &context, const cstring &module_path, const type_definition *surrounding_type, placeholders &parameters);
    };
} // shade

#endif //SHADE_GENERIC_PARAMETER_PARSER_HPP
