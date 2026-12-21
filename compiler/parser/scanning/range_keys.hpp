//
// Created by Laurens Ruijtenberg on 12/09/2026.
//

#ifndef SHADE_PARSER_RANGE_KEYS_HPP
#define SHADE_PARSER_RANGE_KEYS_HPP

#include <string_view>

namespace shade {
    /// A centralized definition of keys used to identify parsed ranges.
    struct range_keys {
        static constexpr std::string_view attribute_type_key = "attribute";
        static constexpr std::string_view attribute_indicator = "attribute_token";
        static constexpr std::string_view attribute_name = "attribute_name";
        static constexpr std::string_view attribute_arguments = "attribute_arguments";

        static constexpr std::string_view private_keyword = "private_keyword";

        static constexpr std::string_view module_type_key = "module";
        static constexpr std::string_view module_keyword = "module_keyword";
        static constexpr std::string_view module_name = "module_name";
        static constexpr std::string_view module_body = "module_body";

        static constexpr std::string_view struct_type_key = "struct";
        static constexpr std::string_view struct_keyword = "struct_keyword";
        static constexpr std::string_view struct_name = "struct_name";
        static constexpr std::string_view struct_body = "struct_body";

        static constexpr std::string_view constructor_type_key = "constructor";
        static constexpr std::string_view constructor_keyword = "constructor_keyword";
        static constexpr std::string_view constructor_arguments = "constructor_arguments";
        static constexpr std::string_view constructor_body = "constructor_body";

        static constexpr std::string_view destructor_type_key = "destructor";
        static constexpr std::string_view destructor_keyword = "destructor_keyword";
        static constexpr std::string_view destructor_arguments = "destructor_arguments";
        static constexpr std::string_view destructor_body = "destructor_body";

        static constexpr std::string_view enum_type_key = "enum";
        static constexpr std::string_view enum_keyword = "enum_keyword";
        static constexpr std::string_view enum_value_type = "enum_value_type";
        static constexpr std::string_view enum_name = "enum_name";
        static constexpr std::string_view enum_body = "enum_body";

        static constexpr std::string_view function_type_key = "function";
        static constexpr std::string_view function_keyword = "function_keyword";
        static constexpr std::string_view function_generic_arguments = "function_generic_arguments";
        static constexpr std::string_view function_return_type_indicator = "function_return_type_indicator";
        static constexpr std::string_view function_return_type = "function_return_type";
        static constexpr std::string_view function_name = "function_name";
        static constexpr std::string_view function_arguments = "function_arguments";
        static constexpr std::string_view function_body = "function_body";

        static constexpr std::string_view external_function_type_key = "external_function";
        static constexpr std::string_view external_function_reference = "external_function_reference";
        static constexpr std::string_view external_function_end = "external_function_end";

        static constexpr std::string_view lambda_type_key = "lambda";
        static constexpr std::string_view lambda_empty_capture_list = "lambda_empty_capture_list";
        static constexpr std::string_view lambda_capture_list = "lambda_capture_list";
        static constexpr std::string_view lambda_body = "lambda_body";

        static constexpr std::string_view generic_type_key = "generic";
        static constexpr std::string_view generic_range = "generic_range";

        static constexpr std::string_view if_type_key = "if";
        static constexpr std::string_view if_keyword = "if_keyword";
        static constexpr std::string_view if_condition = "if_condition";
        static constexpr std::string_view if_body = "if_body";

        static constexpr std::string_view if_else_type_key = "if_else";
        static constexpr std::string_view if_else_keyword = "if_else_keyword";
        static constexpr std::string_view if_else_condition = "if_else_condition";
        static constexpr std::string_view if_else_body = "if_else_body";

        static constexpr std::string_view else_type_key = "else";
        static constexpr std::string_view else_keyword = "else_keyword";
        static constexpr std::string_view else_body = "else_body";

        static constexpr std::string_view for_type_key = "for";
        static constexpr std::string_view for_loop_keyword = "for_loop_keyword";
        static constexpr std::string_view for_loop_instructions = "for_loop_instructions";
        static constexpr std::string_view for_loop_body = "for_loop_body";

        static constexpr std::string_view foreach_type_key = "foreach";
        static constexpr std::string_view foreach_loop_keyword = "foreach_loop_keyword";
        static constexpr std::string_view foreach_loop_header = "foreach_loop_header";
        static constexpr std::string_view foreach_loop_body = "foreach_loop_body";

        static constexpr std::string_view while_type_key = "while";
        static constexpr std::string_view while_loop_keyword = "while_loop_keyword";
        static constexpr std::string_view while_loop_condition = "while_loop_condition";
        static constexpr std::string_view while_loop_body = "while_loop_body";

        static constexpr std::string_view raw_type_key = "raw";
        static constexpr std::string_view raw_scope = "raw_scope";

        static constexpr std::string_view statement_type_key = "statement";
        static constexpr std::string_view statement_expression = "statement_expression";

        static constexpr std::string_view path = "path";

        static constexpr std::string_view type_expression_owning = "type_exp_owned";
        static constexpr std::string_view type_expression_constant = "type_exp_constant";
        static constexpr std::string_view type_expression_reference = "type_exp_reference";
        static constexpr std::string_view type_expression_pointer = "type_exp_pointer";
        static constexpr std::string_view type_expression_typename = "type_exp_typename";
        static constexpr std::string_view type_expression_fixed_array_range = "type_exp_fixed_array_range";
        static constexpr std::string_view type_expression_dynamic_array_range = "type_exp_dynamic_array_range";
        static constexpr std::string_view type_expression_generic_range = "type_exp_generic_range";
    };
} // shade

#endif //SHADE_PARSER_RANGE_KEYS_HPP
