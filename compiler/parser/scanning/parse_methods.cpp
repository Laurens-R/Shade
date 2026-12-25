//
// Created by Laurens Ruijtenberg on 15/09/2026.
//

#include "parse_methods.hpp"

#include "../../lang/spelling.hpp"

#include "range_keys.hpp"

namespace shade {
    parse_methods::parse_methods() {
        init();
    }

    void parse_methods::init() {
        static bool are_parsers_initialized = false;

        if (are_parsers_initialized) {
            return;
        }

        attributes.match_and_capture_token(spelling::attributes::attr_indicator, range_keys::attribute_indicator)
                  .capture_tokens_by_count(1, range_keys::attribute_name)
                  .if_next_token_present(spelling::attributes::attr_begin_arguments)
                  .capture_range(spelling::attributes::attr_begin_arguments, spelling::attributes::attr_end_arguments, range_keys::attribute_arguments)
                  .set_type(range_keys::attribute_type_key);

        modules.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
               .match_and_capture_token(spelling::modules::keyword_module, range_keys::module_keyword)
               .capture_tokens_by_count(1, range_keys::module_name)
               .capture_range(spelling::modules::begin_body, spelling::modules::end_body, range_keys::module_body)
               .set_type(range_keys::module_type_key);

        structs.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
               .match_and_capture_token(spelling::structs::keyword_struct, range_keys::struct_keyword)
               .capture_tokens_by_count(1, range_keys::struct_name)
               .optional_capture_range(spelling::generics::generic_begin, spelling::generics::generic_end, range_keys::generic_range)
               .capture_range(spelling::structs::begin_body, spelling::structs::end_body, range_keys::struct_body)
               .set_type(range_keys::struct_type_key);

        enums.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
             .match_and_capture_token(spelling::enums::keyword_enum, range_keys::enum_keyword)
             //every primitive type is captured, so that one that is not an integer type gets a clear error
             .optional_match_and_capture_any_token({
                 spelling::types::unsigned_int_8, spelling::types::unsigned_int_16, spelling::types::unsigned_int_32, spelling::types::unsigned_int_64,
                 spelling::types::signed_int_8, spelling::types::signed_int_16, spelling::types::signed_int_32, spelling::types::signed_int_64,
                 spelling::types::float_32, spelling::types::float_64, spelling::types::boolean, spelling::types::character, spelling::types::keyword_string
             },
                range_keys::enum_value_type)
             .capture_tokens_by_count(1, range_keys::enum_name)
             //an enum cannot be generic, but generic parameters are captured to report them
             .optional_capture_range(spelling::generics::generic_begin, spelling::generics::generic_end, range_keys::generic_range)
             .capture_range(spelling::enums::begin_body, spelling::enums::end_body, range_keys::enum_body)
             .set_type(range_keys::enum_type_key);

        constructors.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
                    .match_and_capture_token(spelling::structs::keyword_constructor, range_keys::constructor_keyword)
                    .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::constructor_arguments)
                    .capture_range(spelling::functions::begin_body, spelling::functions::end_body, range_keys::constructor_body)
                    .set_type(range_keys::constructor_type_key);

        destructors.match_and_capture_token(spelling::structs::keyword_destructor, range_keys::destructor_keyword)
                   .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::destructor_arguments)
                   .capture_range(spelling::functions::begin_body, spelling::functions::end_body, range_keys::destructor_body)
                   .set_type(range_keys::destructor_type_key);

        const auto with_return_type = [](range_parser &rule) -> range_parser & {
            return rule.optional_match_and_capture_token(spelling::functions::func_return_type, range_keys::function_return_type_indicator)
                       .optional_take_until_if_previous_key(range_keys::function_return_type_indicator, {spelling::functions::begin_body, spelling::actions::end_of_statement}, range_keys::function_return_type);
        };

        functions.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
                 .match_and_capture_token(spelling::functions::keyword_func, range_keys::function_keyword)
                 .capture_tokens_by_count(1, range_keys::function_name)
                 .optional_capture_range(spelling::generics::generic_begin, spelling::generics::generic_end, range_keys::function_generic_arguments)
                 .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::function_arguments);

        with_return_type(functions)
            .capture_range(spelling::functions::begin_body, spelling::functions::end_body, range_keys::function_body)
            .set_type(range_keys::function_type_key);

        external_functions.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
                          .optional_match_and_capture_token(spelling::types::keyword_reference, range_keys::external_function_reference)
                          .match_and_capture_token(spelling::functions::keyword_func, range_keys::function_keyword)
                          .capture_tokens_by_count(1, range_keys::function_name)
                          .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::function_arguments);

        with_return_type(external_functions)
            .match_and_capture_token(spelling::actions::end_of_statement, range_keys::external_function_end)
            .set_type(range_keys::external_function_type_key);

        //the lexer gives `[]` as a single token
        lambdas.optional_match_and_capture_token(spelling::types::dynamic_array, range_keys::lambda_empty_capture_list)
               .optional_capture_range(spelling::functions::lambda_begin_capture, spelling::functions::lambda_end_capture, range_keys::lambda_capture_list)
               .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::function_arguments);

        with_return_type(lambdas)
            .capture_range(spelling::functions::begin_body, spelling::functions::end_body, range_keys::lambda_body)
            .set_type(range_keys::lambda_type_key);

        if_conditional.match_and_capture_token(spelling::conditional::keyword_if, range_keys::if_keyword)
                      .capture_range(spelling::conditional::begin_condition_group, spelling::conditional::end_condition_group, range_keys::if_condition)
                      .capture_range(spelling::conditional::begin_body, spelling::conditional::end_body, range_keys::if_body)
                      .set_type(range_keys::if_type_key);

        if_else_conditional.match_and_capture_token(spelling::conditional::keyword_else, range_keys::else_keyword)
                           .match_and_capture_token(spelling::conditional::keyword_if, range_keys::if_keyword)
                           .capture_range(spelling::conditional::begin_condition_group, spelling::conditional::end_condition_group, range_keys::if_else_condition)
                           .capture_range(spelling::conditional::begin_body, spelling::conditional::end_body, range_keys::if_else_body)
                           .set_type(range_keys::if_else_type_key);

        else_conditional.match_and_capture_token(spelling::conditional::keyword_else, range_keys::else_keyword)
                        .capture_range(spelling::conditional::begin_body, spelling::conditional::end_body, range_keys::else_body)
                        .set_type(range_keys::else_type_key);

        for_loop.match_and_capture_token(spelling::loops::keyword_for, range_keys::for_loop_keyword)
                .capture_range(spelling::loops::begin_conditions, spelling::loops::end_conditions, range_keys::for_loop_instructions)
                .capture_range(spelling::loops::begin_body, spelling::loops::end_body, range_keys::for_loop_body)
                .set_type(range_keys::for_type_key);

        foreach_loop.match_and_capture_token(spelling::loops::keyword_foreach, range_keys::foreach_loop_keyword)
                    .capture_range(spelling::loops::begin_conditions, spelling::loops::end_conditions, range_keys::foreach_loop_header)
                    .capture_range(spelling::loops::begin_body, spelling::loops::end_body, range_keys::foreach_loop_body)
                    .set_type(range_keys::foreach_type_key);

        while_loop.match_and_capture_token(spelling::loops::keyword_while, range_keys::while_loop_keyword)
                  .capture_range(spelling::loops::begin_conditions, spelling::loops::end_conditions, range_keys::while_loop_condition)
                  .capture_range(spelling::loops::begin_body, spelling::loops::end_body, range_keys::while_loop_body)
                  .set_type(range_keys::while_type_key);

        raw_scope.capture_range(spelling::scopes::begin_body, spelling::scopes::end_body, range_keys::raw_scope)
                 .set_type(range_keys::raw_type_key);

        //a `;` inside a body belongs to that body, such as the one of a lambda.
        statements.optional_match_and_capture_token(spelling::visibility::keyword_private, range_keys::private_keyword)
                  .take_token_until_outside_range(spelling::actions::end_of_statement, spelling::scopes::begin_body, spelling::scopes::end_body, range_keys::statement_expression)
                  .set_type(range_keys::statement_type_key);

        const auto with_type_modifiers = [](range_parser &rule) -> range_parser & {
            return rule.optional_match_and_capture_token(spelling::types::keyword_owning, range_keys::type_expression_owning)
                       .optional_match_and_capture_token(spelling::types::keyword_constant, range_keys::type_expression_constant)
                       .optional_match_and_capture_token(spelling::types::keyword_reference, range_keys::type_expression_reference)
                       .optional_capture_repeated_token(spelling::types::keyword_pointer, range_keys::type_expression_pointer);
        };

        with_type_modifiers(type_expressions)
            .capture_joined_tokens(spelling::modules::module_separator, range_keys::type_expression_typename)
            .optional_capture_range_outside_range(spelling::generics::generic_begin, spelling::generics::generic_end, spelling::types::array_index_begin, spelling::types::array_index_end, range_keys::type_expression_generic_range);

        //the return type is a type expression of its own
        with_type_modifiers(function_types)
            .match_and_capture_token(spelling::functions::keyword_func, range_keys::function_keyword)
            .capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::function_arguments)
            .optional_match_and_capture_token(spelling::functions::func_return_type, range_keys::function_return_type_indicator);

        //used repeatedly, because a type can have any number of these
        array_parts.optional_match_and_capture_token(spelling::types::dynamic_array, range_keys::type_expression_dynamic_array_range)
                   .optional_capture_range(spelling::types::array_index_begin, spelling::types::array_index_end, range_keys::type_expression_fixed_array_range);

        paths.capture_joined_tokens(spelling::modules::module_separator, range_keys::path);

        function_arguments.capture_range(spelling::functions::begin_arguments, spelling::functions::end_arguments, range_keys::function_arguments);

        sub_expressions.capture_range(spelling::groups::begin_group, spelling::groups::end_group, range_keys::statement_expression);

        are_parsers_initialized = true;
    }

    parse_methods &parse_methods::get_instance() {
        static parse_methods instance;
        return instance;
    }
} // shade
