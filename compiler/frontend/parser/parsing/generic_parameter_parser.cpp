//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "generic_parameter_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <string_view>

#include <shared/spelling.hpp>

#include "../../meta/generic_scope.hpp"
#include "../../meta/program_structure.hpp"

#include "token_utils.hpp"

namespace shade {
    bool generic_parameter_parser::parse(const std::vector<language_token> &tokens, const parsed_range &range, compile_context &context, const cstring &module_path, const type_definition *surrounding_type, placeholders &parameters) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return false;
        };

        const token_part list = {range.from_token_index + 1, range.to_token_index};

        if (list.is_empty()) {
            return log_error(range.from_token_index, "A list of generic parameters cannot be empty. Leave out the brackets instead.");
        }

        const generic_scope surrounding_scope = {.type = surrounding_type, .function = nullptr};
        bool is_valid = true;

        for (const auto &part : token_utils::split_outside_brackets(tokens, list, spelling::functions::func_argument_separator)) {
            const size_t name_index = part.from_token_index;
            const auto &name_token = tokens[name_index];

            if (part.is_empty() || !token_utils::is_identifier(name_token)) {
                is_valid = log_error(name_index, "Expected the name of a generic parameter.");
                continue;
            }

            if (name_index + 1 != part.end_token_index) {
                is_valid = log_error(name_index + 1, std::format("Expected a `{}` or `{}` after the name of the generic parameter.", spelling::groups::group_separator_arguments, spelling::generics::generic_end));
                continue;
            }

            const bool is_used_in_list = std::ranges::any_of(parameters, [&name_token](const auto &parameter) { return parameter->name == name_token.text; });

            if (is_used_in_list || surrounding_scope.find_parameter(name_token.text) != nullptr || !context.get_program_structure().find_type_definitions(name_token.text, module_path).empty()) {
                is_valid = log_error(name_index, "The name of this generic parameter is already used for a type or another generic parameter.");
                continue;
            }

            parameters.push_back(std::make_shared<type_definition>(type_definition::create_generic_parameter(name_token.text)));
        }

        return is_valid;
    }
} // shade
