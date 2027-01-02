//
// Created by laure on 10/09/2026.
//

#ifndef SHADE_KNOWNTOKENS_HPP
#define SHADE_KNOWNTOKENS_HPP

#include <string_view>

namespace shade {
    namespace spelling {
        namespace compiler {
            inline constexpr std::string_view source_ext = ".shade";
            inline constexpr std::string_view directive_indicator = "#";
        } // compiler

        namespace comments {
            inline constexpr std::string_view begin_line_comment = "//";
            inline constexpr std::string_view begin_block_comment = "/*";
            inline constexpr std::string_view end_block_comment = "*/";
        } // comments

        namespace actions {
            inline constexpr std::string_view end_of_statement = ";";
            inline constexpr std::string_view keyword_return = "return";
            inline constexpr std::string_view keyword_exit = "exit";
        } // actions

        namespace variables {
            inline constexpr std::string_view assignment = "=";
            inline constexpr std::string_view reference_assignment = ":=";
            inline constexpr std::string_view move_assignment = "<-";
            inline constexpr std::string_view literal_null = "null";
            inline constexpr std::string_view keyword_auto_type = "var";
        } // variables

        namespace scopes {
            inline constexpr std::string_view begin_body = "{";
            inline constexpr std::string_view end_body = "}";
        } // scopes

        namespace groups {
            inline constexpr std::string_view begin_group = "(";
            inline constexpr std::string_view end_group = ")";
            inline constexpr std::string_view group_separator_arguments = ",";
            inline constexpr std::string_view group_separator_directives = ";";
        } // groups

        namespace attributes {
            inline constexpr std::string_view attr_indicator = "@";
            inline constexpr std::string_view attr_begin_arguments = groups::begin_group;
            inline constexpr std::string_view attr_end_arguments = groups::end_group;
            inline constexpr std::string_view attr_argument_separator = groups::group_separator_arguments;
            inline constexpr std::string_view external_host = "external_host";
            inline constexpr std::string_view external_c = "external_c";
            inline constexpr std::string_view macro = "macro";
            inline constexpr std::string_view preserve = "preserve";
            inline constexpr std::string_view test = "test";
            inline constexpr std::string_view alias = "alias";
            inline constexpr std::string_view argument_library = "library";
            inline constexpr std::string_view argument_name = "name";
            inline constexpr std::string_view argument_platform = "platform";
        } // attributes

        namespace visibility {
            inline constexpr std::string_view keyword_private = "private";
        } // visibility

        namespace imports {
            /// The first part of the path of an import can be the name of a fixed folder. See /docs/language/modules.md#fixed-folders.
            inline constexpr char fixed_folder_indicator = '$';
            inline constexpr std::string_view project_folder = "$project";
            inline constexpr std::string_view lib_folder = "$lib";
        } // imports

        namespace modules {
            inline constexpr std::string_view keyword_module = "module";
            inline constexpr std::string_view keyword_import = "import";
            inline constexpr std::string_view module_separator = "::";
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
        } // modules

        namespace structs {
            inline constexpr std::string_view keyword_struct = "struct";
            inline constexpr std::string_view keyword_constructor = "constructor";
            inline constexpr std::string_view keyword_destructor = "destructor";
            inline constexpr std::string_view keyword_new = "new";
            inline constexpr std::string_view keyword_this = "this";
            inline constexpr std::string_view member_access = ".";
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
        } // structs

        namespace enums {
            inline constexpr std::string_view keyword_enum = "enum";
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
        } // enums

        namespace functions {
            inline constexpr std::string_view keyword_func = "func";
            inline constexpr std::string_view func_return_statement = "return";
            inline constexpr std::string_view func_return_type = "->";
            inline constexpr std::string_view begin_arguments = groups::begin_group;
            inline constexpr std::string_view end_arguments = groups::end_group;
            inline constexpr std::string_view func_argument_separator = groups::group_separator_arguments;
            inline constexpr std::string_view variable_arguments = "...";
            inline constexpr std::string_view main_function = "main";
            inline constexpr std::string_view keyword_byte_length = "byte_length";
            inline constexpr std::string_view keyword_lengthof = "lengthof";
            inline constexpr std::string_view keyword_simd_abs = "simd_abs";
            inline constexpr std::string_view keyword_simd_all = "simd_all";
            inline constexpr std::string_view keyword_simd_any = "simd_any";
            inline constexpr std::string_view keyword_simd_cast = "simd_cast";
            inline constexpr std::string_view keyword_simd_ceil = "simd_ceil";
            inline constexpr std::string_view keyword_simd_floor = "simd_floor";
            inline constexpr std::string_view keyword_simd_load = "simd_load";
            inline constexpr std::string_view keyword_simd_max = "simd_max";
            inline constexpr std::string_view keyword_simd_min = "simd_min";
            inline constexpr std::string_view keyword_simd_round = "simd_round";
            inline constexpr std::string_view keyword_simd_select = "simd_select";
            inline constexpr std::string_view keyword_simd_shuffle = "simd_shuffle";
            inline constexpr std::string_view keyword_simd_sqrt = "simd_sqrt";
            inline constexpr std::string_view keyword_simd_store = "simd_store";
            inline constexpr std::string_view keyword_simd_sum = "simd_sum";
            inline constexpr std::string_view keyword_simd_trunc = "simd_trunc";
            inline constexpr std::string_view keyword_sizeof = "sizeof";
            inline constexpr std::string_view keyword_substring = "substring";
            inline constexpr std::string_view lambda_begin_capture = "[";
            inline constexpr std::string_view lambda_end_capture = "]";
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
        } // functions

        namespace generics {
            inline constexpr std::string_view generic_begin = "<";
            inline constexpr std::string_view generic_end = ">";
        } // generics

        namespace conditional {
            inline constexpr std::string_view keyword_if = "if";
            inline constexpr std::string_view keyword_else = "else";
            inline constexpr std::string_view begin_condition_group = groups::begin_group;
            inline constexpr std::string_view end_condition_group = groups::end_group;
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
            inline constexpr std::string_view inline_conditional_symbol = "?";
            inline constexpr std::string_view inline_if_else_symbol = ":";
        } // conditional

        namespace loops {
            inline constexpr std::string_view keyword_for = "for";
            inline constexpr std::string_view keyword_foreach = "foreach";
            inline constexpr std::string_view keyword_while = "while";
            inline constexpr std::string_view keyword_in = "in";
            inline constexpr std::string_view keyword_break = "break";
            inline constexpr std::string_view keyword_continue = "continue";
            inline constexpr std::string_view begin_conditions = groups::begin_group;
            inline constexpr std::string_view end_conditions = groups::end_group;
            inline constexpr std::string_view condition_separator = groups::group_separator_directives;
            inline constexpr std::string_view begin_body = scopes::begin_body;
            inline constexpr std::string_view end_body = scopes::end_body;
        } // loops

        namespace operators {
            inline constexpr std::string_view operator_add = "+";
            inline constexpr std::string_view operator_sub = "-";
            inline constexpr std::string_view operator_mul = "*";
            inline constexpr std::string_view operator_div = "/";
            inline constexpr std::string_view operator_mod = "%";
            inline constexpr std::string_view operator_lshift = "<<";
            inline constexpr std::string_view operator_rshift = ">>";
            inline constexpr std::string_view operator_bitwise_and = "&";
            inline constexpr std::string_view operator_bitwise_or = "|";
            inline constexpr std::string_view operator_bitwise_xor = "^";
            inline constexpr std::string_view operator_bitwise_not = "~";
            inline constexpr std::string_view operator_increment = "++";
            inline constexpr std::string_view operator_decrement = "--";
            inline constexpr std::string_view operator_add_assign = "+=";
            inline constexpr std::string_view operator_sub_assign = "-=";
            inline constexpr std::string_view operator_mul_assign = "*=";
            inline constexpr std::string_view operator_div_assign = "/=";
            inline constexpr std::string_view operator_mod_assign = "%=";
            inline constexpr std::string_view operator_lshift_assign = "<<=";
            inline constexpr std::string_view operator_rshift_assign = ">>=";
            inline constexpr std::string_view operator_bitwise_or_assign = "|=";
            inline constexpr std::string_view operator_bitwise_xor_assign = "^=";
            inline constexpr std::string_view operator_bitwise_and_assign = "&=";
        } // operators

        namespace comparisons {
            inline constexpr std::string_view comparison_equal = "==";
            inline constexpr std::string_view comparison_not_equal = "!=";
            inline constexpr std::string_view comparison_reference_equal = ":==";
            inline constexpr std::string_view comparison_reference_not_equal = "!==";
            inline constexpr std::string_view comparison_greater = ">";
            inline constexpr std::string_view comparison_less = "<";
            inline constexpr std::string_view comparison_greater_equal = ">=";
            inline constexpr std::string_view comparison_less_equal = "<=";
        } // comparisons

        namespace logic {
            inline constexpr std::string_view logic_not = "!";
            inline constexpr std::string_view logic_and = "&&";
            inline constexpr std::string_view logic_or = "||";
        } // logic

        namespace literals {
            inline constexpr std::string_view keyword_true = "true";
            inline constexpr std::string_view keyword_false = "false";
            inline constexpr std::string_view literal_string_indicator = "\"";
            inline constexpr std::string_view literal_negative_number = operators::operator_sub;
            inline constexpr std::string_view literal_decimal_symbol = ".";
            inline constexpr std::string_view literal_character_indicator = "'";
            inline constexpr std::string_view literal_hexadecimal_prefix = "0x";
            inline constexpr std::string_view literal_binary_prefix = "0b";
            inline constexpr std::string_view literal_digit_separator = "_";
            inline constexpr std::string_view literal_escape_indicator = "\\";
            /// The characters after the escape indicator. The indicator itself and both kinds of quotes can follow it as well. See /docs/language/lexical-structure.md#escape-sequences.
            inline constexpr char escape_newline = 'n';
            inline constexpr char escape_tab = 't';
            inline constexpr char escape_carriage_return = 'r';
            inline constexpr char escape_null = '0';
            inline constexpr char escape_byte = 'x';
            inline constexpr char escape_code_point = 'u';
            inline constexpr std::string_view begin_code_point = scopes::begin_body;
            inline constexpr std::string_view end_code_point = scopes::end_body;
            /// Both stand between a number and its exponent.
            inline constexpr char exponent_lower_case = 'e';
            inline constexpr char exponent_upper_case = 'E';
        } // literals

        namespace types {
            inline constexpr std::string_view keyword_owning = "owned";
            inline constexpr std::string_view keyword_constant = "const";
            inline constexpr std::string_view keyword_reference = "ref";
            inline constexpr std::string_view keyword_pointer = "ptr";
            inline constexpr std::string_view keyword_string = "string";
            inline constexpr std::string_view boolean = "bool";
            inline constexpr std::string_view character = "char";
            inline constexpr std::string_view unsigned_int_8 = "u8";
            inline constexpr std::string_view unsigned_int_16 = "u16";
            inline constexpr std::string_view unsigned_int_32 = "u32";
            inline constexpr std::string_view unsigned_int_64 = "u64";
            inline constexpr std::string_view signed_int_8 = "i8";
            inline constexpr std::string_view signed_int_16 = "i16";
            inline constexpr std::string_view signed_int_32 = "i32";
            inline constexpr std::string_view signed_int_64 = "i64";
            inline constexpr std::string_view float_32 = "f32";
            inline constexpr std::string_view float_64 = "f64";
            inline constexpr std::string_view simd_128 = "simd128";
            inline constexpr std::string_view simd_256 = "simd256";
            inline constexpr std::string_view array_index_begin = "[";
            inline constexpr std::string_view array_index_end = "]";
            inline constexpr std::string_view dynamic_array = "[]";
        } // types
    } // spelling
} // shade

#endif //SHADE_KNOWNTOKENS_HPP
