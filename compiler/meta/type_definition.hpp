//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_TYPE_INFORMATION_H
#define SHADE_TYPE_INFORMATION_H

#include <deque>
#include <expected>
#include <memory>
#include <vector>

#include "function_definition.hpp"
#include "instance_origin.hpp"
#include "type_error.hpp"
#include "variable_definition.hpp"

#include <shared/utils/cstring.hpp>
#include <vendor/xxhash/xxhash.hpp>

namespace shade {
    enum class primitive_types {
        boolean,
        i8,
        i16,
        i32,
        i64,
        u8,
        u16,
        u32,
        u64,
        f32,
        f64,
        string,
        nothing,
        unknown
    };

    enum class reference_type {
        reference, pointer, none
    };

    struct type_definition;

    struct enum_entry {
        cstring name = cstring::empty();
        cstring value = cstring::empty();
    };

    enum class generics_error {
        not_a_generic_type,
        target_type_does_not_exist,
        generic_count_mismatch,
        incomplete_type
    };

    struct ast_node;
    struct module_definition;
    struct parsed_ranges;

    /**
     * A type_definition represents any type in the language. Even primitive types.
     */
    struct type_definition final {
    private:
        /// Makes this type the owner of a method in `methods`.
        void attach_method(function_definition &method);

    public:
        /**
         * All generics that have been specified as potential arguments for the type.
         */
        std::vector<cstring> generics;

        /**
         * The placeholders for the generics, in the same order. Types inside the struct refer to them.
         * They are shared between copies of the type, so that those types stay valid.
         */
        std::vector<std::shared_ptr<type_definition>> generic_parameters;

        /**
         * All the fields that belong to the type.
         */
        std::vector<variable_definition> fields;

        /**
         * All the methods that belong to the type. A deque, because the program structure keeps pointers to them.
         */
        std::deque<function_definition> methods;

        /**
         * All the enum entries that belong to the type.
         */
        std::vector<enum_entry> enum_entries;

        /**
         * The name of the type without the path. (eg: file)
         */
        cstring name = cstring::empty();

        /**
         * The path to the module that contains the type. (eg: std::io)
         */
        cstring module_path = cstring::empty();

        /**
         * The full path to the type (eg: std::io::file)
         */
        cstring full_path = cstring::empty();

        /**
         * If the type is a primitive type, this fields defines which primitive type it is.
         */
        primitive_types primitive_type = primitive_types::unknown;

        /**
         * If the field is either a reference or a pointer, this field defines which one it is.
         */
        reference_type reference_type = reference_type::none;

        /**
         * The ast_node that represents this type.
         */
        ast_node *related_node = nullptr;

        /**
         * The module_definition to which this type belongs.
         */
        module_definition *related_module = nullptr;

        /**
         * The parsed_ranges instance that represents the parsed tokens for this type.
         */
        parsed_ranges * related_token_capture = nullptr;

        /**
         * Whether the type is a primitive type.
         */
        bool is_primitive = false;

        /**
         * Whether the type is a struct type.
         */
        bool is_struct = false;

        /**
         * Whether the type is an enum type. enum_entries will contain all the enum entries that belong to the type.
         */
        bool is_enum = false;

        /**
         * Whether the type contains generic arguments an thus needs to be monomorphized.
         */
        bool is_generic_type = false;

        /**
         * The generic struct that this type is an instance of. Empty for every other type.
         */
        const type_definition *generic_type = nullptr;

        /**
         * The arguments of an instance, in the order of the generic parameters of its generic struct.
         */
        std::vector<type_expression> generic_arguments;

        /**
         * Why this instance exists. Only used for an instance.
         */
        instance_origin origin;

        ~type_definition() = default;

        [[nodiscard]] bool is_signed_integer() const {
            return is_primitive && primitive_type >= primitive_types::i8 && primitive_type <= primitive_types::i64;
        }

        [[nodiscard]] bool is_integer() const {
            return is_primitive && primitive_type >= primitive_types::i8 && primitive_type <= primitive_types::u64;
        }

        [[nodiscard]] bool is_floating_point() const {
            return is_primitive && (primitive_type == primitive_types::f32 || primitive_type == primitive_types::f64);
        }

        /// Whether this is the placeholder for a generic parameter, so that the actual type is not known yet.
        [[nodiscard]] bool is_generic_parameter() const {
            return is_generic_type && !is_struct && !is_enum;
        }

        /**
         * Calculates the size of the type, taking alignment into account.
         * @return The size of the type.
         */
        [[nodiscard]] size_t get_size() const;

        /**
         * Calculates the alignment of the type: that of a struct is the largest alignment of its fields, as in C.
         * @return The alignment of the type, which is at least 1.
         */
        [[nodiscard]] size_t get_alignment() const;

        /**
         * Checks if a value of this type has a value of the other type in it, directly or in one of its fields.
         * A reference, pointer or dynamic array does not count, because its value is stored separately.
         * @return True if the other type is this type, or a part of it.
         */
        [[nodiscard]] bool contains_by_value(const type_definition &other) const;

        /**
         * Calculates the hash of the type.
         * @return The hash of the type.
         */
        [[nodiscard]] uint64_t get_hash() const;

        /**
         * (Re)Calculates the offsets of the fields of the type, taking the alignment into account.
         * Needed again when the type of a field has changed, for example because it got more fields itself.
         */
        void calculate_offsets();

        /**
         * Checks if the type in its current configuration is a valid type definition
         * @return True if the type is valid, false otherwise.
         */
        [[nodiscard]] bool are_fields_valid() const;

        /**
         * Adds a field to the type definition. Throws if there is no type, or if the struct would contain itself.
         * @param field_name The name of the field.
         * @param type The type of the field.
         */
        void add_field(const cstring &field_name, const type_expression &type);

        variable_definition *find_field(const cstring &name);

        /**
         * Makes this a generic type.
         * @param parameters The placeholders for its generic parameters.
         */
        void set_generic_parameters(const std::vector<std::shared_ptr<type_definition>> &parameters);

        /**
         * Adds a method to the type definition.
         * @param func_def The function definition of the method.
         * @return A pointer to the added method.
         */
        function_definition *add_method(const function_definition &func_def);

        function_definition *find_method(const cstring & name);

        /**
         * Finds all methods with the given name. There can be several if their parameter types differ. Constructors and the destructor do not count.
         */
        std::vector<function_definition *> find_methods(const cstring & name);

        /**
         * Finds all constructors, in the order of the source.
         */
        std::vector<function_definition *> find_constructors();

        /**
         * Finds the destructor. Returns nullptr if there is none.
         */
        function_definition *find_destructor();

        /**
         * Makes the type, including its methods, part of a module. Its path follows from the module and its name.
         * @param parent_module The module that stores the type.
         */
        void attach_to_module(module_definition &parent_module);

        /**
         * Replaces the generic parameters of this type in a type that is used inside it, such as the type of a field.
         * @param type The type that can contain generic parameters.
         * @param arguments The generic arguments, in the order of `generics`.
         * @return The type with the arguments filled in. An error if the modifiers cannot be combined, or if the number of arguments is wrong.
         */
        [[nodiscard]] std::expected<type_expression, type_error> fill_in_generics(const type_expression &type, const std::vector<type_expression> &arguments) const;

        /**
         * Creates an instance of this generic type without any contents.
         * @param arguments The generic arguments, in the order of `generics`.
         * @return The instance. Its name contains the arguments, such as `box<i32>`.
         */
        [[nodiscard]] type_definition create_instance(const std::vector<type_expression> &arguments) const;

        /**
         * Monomorphizes the type definition based on the provided types. The generic type itself does not change.
         * The methods still belong to the generic type, until the result is added to a module.
         * A type in a field or signature of which the modifiers cannot be combined becomes invalid.
         * @param arguments The generic arguments, in the order of `generics`.
         * @return The monomorphized type definition.
         */
        std::expected<type_definition, generics_error> monomorphize(const std::vector<type_expression> &arguments) const;

        /**
         * Creates a type definition for a primitive type.
         * @param primitive_type The primitive type.
         * @return The type definition for the primitive type.
         */
        static type_definition get_for_primitive_type(primitive_types primitive_type);

        /**
         * Creates a type definition for a struct.
         * @param full_path The full path of the struct.
         * @param related_node The related AST node.
         * @return The type definition for the struct.
         */
        static type_definition create(const cstring &full_path, ast_node *related_node = nullptr);

        /**
         * Creates the placeholder for a generic parameter.
         * @param name The name of the parameter, such as `T`.
         * @return The placeholder, which has no size of its own.
         */
        static type_definition create_generic_parameter(const cstring &name);

    };
}


#endif //SHADE_TYPE_INFORMATION_H
