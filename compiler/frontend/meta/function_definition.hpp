//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_FUNCTION_H
#define SHADE_FUNCTION_H

#include <cstddef>
#include <deque>
#include <expected>
#include <memory>
#include <optional>
#include <vector>

#include "../../../shared/utils/cstring.hpp"

#include "attribute_instance.hpp"
#include "function_kind.hpp"
#include "generated_origin.hpp"
#include "instance_origin.hpp"
#include "name_table.hpp"
#include "source_position.hpp"
#include "source_range.hpp"
#include "type_error.hpp"
#include "type_expression.hpp"
#include "variable_definition.hpp"

namespace shade {
    struct type_definition;

    struct ast_node;

    struct function_argument {
        cstring name;
        type_expression type;
        /// The value if the argument is left out of a call. Empty if it is required.
        std::shared_ptr<ast_node> default_value;
        /// The first token after the declaration.
        size_t declaration_end_token_index = 0;
        /// Line 0 if there is no valid name, or if the parameter is not in the source.
        source_position name_position;
        /// Whether an error has been logged for the declaration.
        bool has_errors = false;
    };

    struct module_definition;
    struct parsed_ranges;

    struct function_definition final {
        /// The placeholders for the generic parameters of the function itself, without those of its struct.
        std::vector<std::shared_ptr<type_definition>> generic_parameters;
        std::vector<function_argument> arguments;
        /// The attributes before the declaration, in the order of the source.
        std::vector<attribute_instance> attributes;
        /// A deque, because AST nodes keep pointers to the types of the variables.
        std::deque<variable_definition> variables;
        /// Only used by the methods that find, hide and remove the variables.
        name_table variable_names;
        cstring name;
        cstring full_path;
        cstring parent_path;

        std::shared_ptr<std::vector<ast_node>> ast;
        module_definition *related_module = nullptr;
        parsed_ranges *related_token_capture = nullptr;
        /// The name in the source, or the keyword of a constructor or destructor. An instance has that of its template. Line 0 for a generated function.
        source_position name_position;
        /// Also set for a lambda. An instance has that of its template.
        source_range range;
        type_definition *related_type = nullptr;
        type_expression return_type{};
        /// The type of `this`. Void outside a method.
        type_expression this_type{};

        function_kind kind = function_kind::function;
        bool has_return_type = false;
        /// Also true for a constructor or destructor.
        bool is_method = false;
        /// Whether the function is declared without a body. Its implementation follows from `attributes`, see /docs/compiler/parser/attributes.md#external-functions.
        bool is_external = false;
        /// Whether a call can have any number of arguments after the parameters, because the declaration ends with `...`. Only for a C function.
        bool has_variable_arguments = false;
        /// Whether the function can only be used inside its struct or module.
        bool is_private = false;
        /// False if an error has been logged for the signature, so that the number, names and types of the parameters are not certain.
        bool is_signature_valid = true;
        /// Whether an error has been logged for the signature or the body.
        bool has_errors = false;

        /// The function that an instance was made from. For a method of an instance of a struct, this is the method of the generic struct.
        const function_definition *generic_function = nullptr;
        /// The arguments of an instance, in the order of the generic parameters of the function itself.
        std::vector<type_expression> generic_arguments;
        /// Why this instance exists. Only used if the function has generic arguments.
        instance_origin origin;
        /// For a function in an instance or an instance itself: whether the types in its signature refer to instances as well. That is only needed when it is used.
        bool is_signature_complete = false;
        /// For a function in an instance or an instance itself: whether its body is in the queue, or has been parsed.
        bool is_used = false;
        /// The place outside generic code where a function in an instance or an instance itself is used first. Only set if `is_used` is true.
        source_position first_use;
        /// The closing `}` of the body. Not set if there is no body.
        source_position end_of_body;
        /// Why this function exists if it is not in the source. Empty for every other function, and for a method of a generated struct.
        std::optional<generated_origin> generated_from;
        /// Only for an external function that is used as a value: the function around it, of which the address is that value.
        function_definition *value_function = nullptr;

        /// Why this function, or the struct of a method, exists if it is not in the source.
        [[nodiscard]] const std::optional<generated_origin> &get_generated_origin() const;

        /// Whether this is the method of a lambda. It gets the address of its struct as an object, and `this` in its body means something else.
        [[nodiscard]] bool is_lambda() const;

        /// Whether this is the function around an external function. An error in it belongs to the call of the value.
        [[nodiscard]] bool is_external_function_value() const;

        /// Whether the function is implemented in a C library, so that only the types of C can be used.
        [[nodiscard]] bool is_implemented_in_c() const;

        /// Whether this is the function that the language calls after the module-level statements. See /docs/language/modules.md#program-start.
        [[nodiscard]] bool is_main() const;

        /// Whether it has the attribute `@macro`. See /docs/language/attributes.md#macros.
        [[nodiscard]] bool is_macro() const;

        /// Whether it has the attribute `@preserve` itself. A function without it can be preserved as well, see `preserved_definitions`.
        [[nodiscard]] bool has_preserve_attribute() const;

        /// Whether it has the attribute `@test`. See /docs/language/attributes.md#tests.
        [[nodiscard]] bool is_test() const;

        /// The function with the construct that this function, or its struct, was generated for. Returns nullptr if there is none.
        [[nodiscard]] const function_definition *get_surrounding_function() const;

        /// The function in the source, or the instance of it, that this function was generated for at any depth. The function itself if it is not generated for another one.
        [[nodiscard]] const function_definition &get_source_function() const;

        /// The type of `this`: a `ref` to the struct of a method. A generic struct has its own parameters as arguments. Void outside a method.
        [[nodiscard]] type_expression create_this_type() const;

        /// Whether the function has generic parameters, belongs to a struct that has them, or was generated for such a function. Its types are then not complete.
        [[nodiscard]] bool is_generic() const;

        static function_definition create(const cstring &full_path, bool is_method);

        /// An instance with the types in the signature filled in. A type of which the modifiers cannot be combined becomes invalid. There must be as many arguments as generic parameters.
        [[nodiscard]] function_definition monomorphize(const std::vector<type_expression> &type_arguments) const;

        /// A copy without a body that was made from this function, in which every type of the signature is replaced by the result of `fill_in`.
        [[nodiscard]] function_definition create_with_types(const auto &fill_in) const {
            function_definition function = *this;
            function.generic_function = this;
            function.clear_variables();
            function.ast = nullptr;
            function.is_signature_complete = false;
            function.is_used = false;
            function.first_use = {};
            function.end_of_body = {};

            function.return_type.replace_with(fill_in(function.return_type));
            function.this_type.replace_with(fill_in(function.this_type));

            for (auto &argument : function.arguments) {
                argument.type.replace_with(fill_in(argument.type));
            }

            return function;
        }

        /// The type of the function when it is used as a value, such as `ref func(i32) -> bool`.
        [[nodiscard]] type_expression get_type() const;

        /// Replaces the generic parameters of the function itself in a type, see `type_expression::fill_in_generics`.
        [[nodiscard]] std::expected<type_expression, type_error> fill_in_generics(const type_expression &type, const std::vector<type_expression> &type_arguments) const;

        /// Adds a copy of the variable behind the existing ones. Throws if it has no type.
        void add_variable(const variable_definition &variable);

        /// Removes all variables, so that the body can be parsed again.
        void clear_variables();

        /// Finds a variable that is visible at this point in the function.
        variable_definition *find_variable(const cstring &name);
        function_argument *find_argument(const cstring &name);

        /// Whether every parameter has a default value. Also true if the parameters are not certain.
        [[nodiscard]] bool can_be_called_without_values() const;

        /// Ends a block: the variables from the given index on are no longer visible.
        void hide_variables_from(size_t variable_index);
    };
} // shade

#endif //SHADE_FUNCTION_H
