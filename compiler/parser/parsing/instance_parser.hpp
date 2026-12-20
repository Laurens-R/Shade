//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_INSTANCE_PARSER_HPP
#define SHADE_INSTANCE_PARSER_HPP

#include <expected>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/chosen_function.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/instance_origin.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"

namespace shade {
    /// Creates the instances of generic structs and functions, and gives them their contents.
    /// See /docs/compiler/parser/struct-instances.md#instances-of-generic-structs and /docs/compiler/parser/function-instances.md#instances-of-generic-functions.
    class instance_parser {
        private:
            static type_definition *find_or_create(const type_expression &type, const language_token &token, compile_context &context);
            /// Returns nullptr if there are too many levels; the error has then been logged.
            static function_definition *find_or_create_function(function_definition &function, const std::vector<type_expression> &generic_arguments, const language_token &token, compile_context &context);
            /// Stores why a new instance is needed. Returns false if it cannot be created, because there are too many levels.
            static bool set_origin(instance_origin &origin, const language_token &token, compile_context &context);
            /// Calculates the sizes of arrays that no longer depend on a generic parameter. The type becomes invalid after an error.
            static void calculate_sizes(type_expression &type, const language_token &token, compile_context &context);
            static void report_too_many_levels(const instance_origin &instance, compile_context &context);
            static void fill_methods(type_definition &instance, compile_context &context);
            static void fill_default_lists(type_definition &instance, compile_context &context);
            /// Reports the types in a signature of which the modifiers cannot be combined. Returns false if there are any.
            static bool validate_signature(const function_definition &function, compile_context &context);
            /// Reports why a type cannot be filled in. Returns false if it was an error in the source.
            static bool validate_type(const type_expression &type, const type_expression &generic_type, const auto &fill_in, compile_context &context);
        public:
            /// Lets every generic struct with complete arguments in a type refer to its instance. A new one is created if needed.
            static void use_instances(type_expression &type, const language_token &token, compile_context &context);

            /// Must be called for every function that is called or used as a value. Returns the instance for the generic arguments, or the function itself if it needs none.
            /// Puts the body in the queue if this is the first use outside a generic struct or function. Returns nullptr after logging an error.
            static function_definition *use_function(const chosen_function &choice, const language_token &token, const function_definition *calling_function, compile_context &context);

            /// An error if a constructor is private, and the calling function does not belong to its struct. The calling function is nullptr outside a function.
            static std::expected<void, type_error> check_constructor_access(const function_definition &constructor, const function_definition *calling_function);

            /// Must be called wherever a value gets its zero value, because that can call constructors. An error if the type has no zero value that can be used in the calling function.
            static std::expected<void, type_error> use_zero_value(const type_expression &type, const language_token &token, const function_definition *calling_function, compile_context &context);

            /// Fills in the arguments of an instance in the fields of its generic struct, which must be known.
            static void fill_fields(type_definition &instance, compile_context &context);

            /// Gives all new instances as much of their contents as is possible at this point of pass 2.
            static void fill_instances(compile_context &context);

            /// Parses the bodies of all functions in the queue, and of the functions that they use.
            static void parse_used_functions(compile_context &context);
    };
} // shade

#endif //SHADE_INSTANCE_PARSER_HPP
