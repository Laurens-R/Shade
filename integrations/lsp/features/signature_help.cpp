//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "signature_help.hpp"

#include <algorithm>
#include <cstddef>
#include <variant>
#include <vector>

#include <compiler/frontend/lang/spelling.hpp>
#include <compiler/frontend/meta/function_kind.hpp>

#include "../declaration_text.hpp"
#include "../definition_finder.hpp"
#include "../name_reader.hpp"

namespace shade {
    namespace {
        struct open_call {
            /// The value that is called.
            std::vector<name_part> parts;
            /// The number of commas before the cursor.
            size_t argument_index = 0;
        };

        /// The innermost call of which the bracket is still open.
        std::optional<open_call> find_open_call(const std::vector<language_token> &tokens) {
            size_t comma_count = 0;

            for (size_t index = tokens.size(); index-- > 0;) {
                const auto &token = tokens[index];

                if (name_reader::is_closing_bracket(token)) {
                    const auto opening_bracket = name_reader::find_opening_bracket(tokens, index);

                    if (!opening_bracket) {
                        return std::nullopt;
                    }

                    index = *opening_bracket;
                } else if (token.has_spelling(spelling::functions::func_argument_separator)) {
                    ++comma_count;
                } else if (name_reader::is_opening_bracket(token)) {
                    const bool is_call = token.has_spelling(spelling::groups::begin_group) && index > 0;

                    if (auto parts = is_call ? name_reader::read(tokens, index - 1) : std::nullopt) {
                        //the parameters of a function that is being declared are not arguments
                        const bool is_declaration = index > 1 && tokens[index - 2].has_spelling(spelling::functions::keyword_func);

                        return is_declaration ? std::nullopt : std::optional(open_call{.parts = std::move(*parts), .argument_index = comma_count});
                    }

                    //the commas belong to a list or an index in an argument
                    comma_count = 0;
                }
            }

            return std::nullopt;
        }

        /// The functions that a call can use. For a struct, these are its constructors.
        std::vector<const function_definition *> get_functions(const std::vector<found_definition> &definitions) {
            std::vector<const function_definition *> functions;

            for (const auto &definition : definitions) {
                if (const auto *const *const function = std::get_if<const function_definition *>(&definition)) {
                    functions.push_back(*function);
                } else if (auto *const *const type = std::get_if<type_definition *>(&definition)) {
                    functions.append_range((*type)->find_constructors());
                }
            }

            return functions;
        }
    }

    std::optional<signature_list> signature_help::get(program_analysis &analysis, const editor_cursor &cursor) {
        const auto tokens = cursor.text.read_before(cursor.position).first;
        const auto position = analysis.find_position(cursor.path, cursor.text.get_position(cursor.position));
        const auto call = find_open_call(tokens);

        if (!call || !position) {
            return std::nullopt;
        }

        const definition_finder finder(analysis.get_program_structure());
        const auto functions = get_functions(finder.find(call->parts, finder.find_place(*position)));

        if (functions.empty()) {
            return std::nullopt;
        }

        signature_list list = {.active_parameter = call->argument_index};

        for (const auto *const function : functions) {
            list.signatures.push_back({.text = declaration_text::get(function), .parameters = declaration_text::get_parameters(*function)});
        }

        //the first one that can have the argument at the cursor
        const auto fitting_function = std::ranges::find_if(functions, [&call](const function_definition *function) {
            return function->has_variable_arguments || call->argument_index < function->arguments.size();
        });

        if (fitting_function != functions.end()) {
            list.active_signature = static_cast<size_t>(fitting_function - functions.begin());
            //every argument from the `...` on belongs to it
            list.active_parameter = std::min(call->argument_index, list.signatures[list.active_signature].parameters.size() - 1);
        }

        return list;
    }
} // shade
