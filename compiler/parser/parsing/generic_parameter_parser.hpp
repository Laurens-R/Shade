//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_GENERIC_PARAMETER_PARSER_HPP
#define SHADE_GENERIC_PARAMETER_PARSER_HPP

#include <memory>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../compilecontext.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_definition.hpp"
#include "../scanning/parsedranges.hpp"

namespace shade {
    /// Parses the generic parameters in the declaration of a struct or function, such as `<T, U>`.
    class generic_parameter_parser {
        public:
            using placeholders = std::vector<std::shared_ptr<type_definition>>;

            /**
             * Creates a placeholder for each parameter. All types must be registered before this.
             * @param range The parameters, including the `<` and `>`.
             * @param module_path The module of the declaration, to check that the names are not used for a type yet.
             * @param surrounding_type The struct of a method, nullptr otherwise.
             * @param parameters Receives the placeholders, without the invalid ones.
             * @return False if one of the parameters is invalid. The error has then been logged.
             */
            static bool parse(const std::vector<language_token> &tokens, const parsed_range &range, compile_context &context, const cstring &module_path, const type_definition *surrounding_type, placeholders &parameters);
    };
} // shade

#endif //SHADE_GENERIC_PARAMETER_PARSER_HPP
