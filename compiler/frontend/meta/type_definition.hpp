//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_TYPE_INFORMATION_H
#define SHADE_TYPE_INFORMATION_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <expected>
#include <memory>
#include <optional>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "attribute_instance.hpp"
#include "function_definition.hpp"
#include "generated_origin.hpp"
#include "instance_origin.hpp"
#include "layout_state.hpp"
#include "name_table.hpp"
#include "source_position.hpp"
#include "source_range.hpp"
#include "type_error.hpp"
#include "type_expression.hpp"
#include "variable_definition.hpp"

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
        character,
        string,
        /// A `simd128<T>` or `simd256<T>`, see `simd_type`.
        simd,
        nothing,
        unknown
    };

    struct type_definition;

    /// A name of an enum with its value. See /docs/compiler/parser/enums.md#names-and-values.
    struct enum_entry {
        cstring name = cstring::empty();
        /// The name in the source.
        source_position name_position;
        /// The bits of the value in the integer type of the enum. A signed value is extended, so -1 is 0xFFFFFFFFFFFFFFFF in every type.
        uint64_t value = 0;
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

    /// What follows from all fields inside a struct, at any depth. See /docs/compiler/parser/definitions.md#stored-sizes.
    struct known_layout {
        size_t size = 0;
        size_t alignment = 1;
        bool contains_string = false;
        bool contains_fixed_array = false;
        bool are_fields_valid = false;
    };

    /// A type_definition represents any type in the language. Even primitive types.
    struct type_definition final {
        private:
            name_table p_field_names;
            name_table p_method_names;
            /// Mutable, because a lookup adds the new names to the table.
            mutable name_table p_enum_entry_names;

            /// Only set if `layout` is `known`, and only for a struct.
            std::optional<known_layout> p_known_layout;
            /// Whether the fields of this struct are known, and those of every struct in it. Once that is so, it stays so.
            mutable bool p_are_contents_known = false;

            [[nodiscard]] bool are_contents_known() const;

            /// The same as `contains_by_value`. Skips the structs that have already been visited.
            [[nodiscard]] bool contains_by_value(const type_definition &other, std::vector<const type_definition *> &visited_structs) const;

            /// Makes this type the owner of a method in `methods`.
            void attach_method(function_definition &method);

        public:
            /// All generics that have been specified as potential arguments for the type.
            std::vector<cstring> generics;

            /// The number of generic parameters in the source. Structs with the same path differ in it, see /docs/compiler/parser/definitions.md#structs-with-the-same-name.
            /// It is known before `generics`, and also counts the invalid ones. An enum, a primitive type and an instance have 0, and the generic SIMD types 1.
            size_t generic_parameter_count = 0;

            /// The placeholders for the generics, in the same order. Types inside the struct refer to them.
            /// They are shared between copies of the type, so that those types stay valid.
            std::vector<std::shared_ptr<type_definition>> generic_parameters;

            /// All the fields that belong to the type. A deque, because AST nodes keep pointers to their types.
            std::deque<variable_definition> fields;

            /// Whether `fields` is complete. Only used for a struct.
            bool are_fields_known = false;

            /// Whether a field is not in `fields`, because of an error in it.
            bool has_missing_fields = false;

            /// Used for a struct, and for an enum: it is `in_progress` while the names of an enum are parsed, and `known` afterwards.
            layout_state layout = layout_state::unknown;

            /// All the methods that belong to the type. A deque, because the program structure keeps pointers to them.
            std::deque<function_definition> methods;

            /// All the enum entries that belong to the type.
            std::vector<enum_entry> enum_entries;

            /// The attributes before the declaration, in the order of the source.
            std::vector<attribute_instance> attributes;

            /// Only set for an alias: the built-in type of which the fields name the elements, such as `simd128<f32>`. See /docs/compiler/parser/aliases.md#the-original-type.
            std::optional<type_expression> original_type;

            /// The name of the type without the path, such as `file`.
            cstring name = cstring::empty();

            /// The path to the module that contains the type, such as `std::io`.
            cstring module_path = cstring::empty();

            /// The full path to the type, such as `std::io::file`.
            cstring full_path = cstring::empty();

            /// If the type is a primitive type, this field defines which primitive type it is.
            primitive_types primitive_type = primitive_types::unknown;

            /// Only used for an enum: the integer type in which its values are stored.
            primitive_types enum_type = primitive_types::i32;

            /// The ast_node that represents this type.
            ast_node *related_node = nullptr;

            /// The module_definition to which this type belongs.
            module_definition *related_module = nullptr;

            /// The name of a struct or enum in the source. An instance has the name of its generic struct.
            source_position name_position;
            /// An instance has that of its generic struct.
            source_range range;

            /// The parsed_ranges instance that represents the parsed tokens for this type.
            parsed_ranges *related_token_capture = nullptr;

            /// Whether the type is a primitive type.
            bool is_primitive = false;

            /// Whether the type is a struct type.
            bool is_struct = false;

            /// Whether the type is an enum type. The entries that belong to it are then in `enum_entries`.
            bool is_enum = false;

            /// Whether the type can only be used inside the module that contains it.
            bool is_private = false;

            /// Whether an error has been logged for the name, the generic parameters, the fields or the size. The methods have their own marks.
            bool has_errors = false;

            /// Whether the type contains generic arguments and thus needs to be monomorphized.
            bool is_generic_type = false;

            /// The generic struct or SIMD type that this type is an instance of. Empty for every other type.
            const type_definition *generic_type = nullptr;

            /// The arguments of an instance, in the order of the generic parameters of its generic struct.
            std::vector<type_expression> generic_arguments;

            /// Why this instance exists. Only used for an instance.
            instance_origin origin;

            /// Why this type exists if it is not in the source. Empty for every other type.
            std::optional<generated_origin> generated_from;

            /// Whether a later step must skip the type, because it is generic or was generated for generic code.
            [[nodiscard]] bool is_template() const;

            /// Whether this is the struct with the captured variables of a lambda.
            [[nodiscard]] bool is_lambda() const;

            /// Whether it has the attribute `@preserve` itself. A struct without it can be preserved as well, see `preserved_definitions`.
            [[nodiscard]] bool has_preserve_attribute() const;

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
                return is_generic_type && !is_struct && !is_enum && !is_primitive;
            }

            /// The size of the type, taking alignment into account. It is calculated again each time until the layout of a struct is known.
            [[nodiscard]] size_t get_size() const;

            /// The alignment of the type, which is at least 1. That of a struct is the largest alignment of its fields, as in C.
            [[nodiscard]] size_t get_alignment() const;

            /// Whether a value of this type has a value of the other type in it, directly or in one of its fields. Also true if both are the same type.
            /// A reference, pointer or dynamic array does not count, because its value is stored separately.
            [[nodiscard]] bool contains_by_value(const type_definition &other) const;

            /// Whether this is a string, or a struct with one in it, directly or in a fixed array.
            [[nodiscard]] bool contains_string() const;

            /// Whether this is a struct with a fixed array in it.
            [[nodiscard]] bool contains_fixed_array() const;

            /// Whether every field of a struct has a type of which the size is known and possible, see `type_expression::has_valid_size`.
            [[nodiscard]] bool have_fields_valid_sizes() const;

            /// Stores the size and everything else that follows from the fields. The fields and their types must not change any more.
            void set_layout_known();

            /// Calculates the hash of the type from its full path. Throws if it has no full path.
            [[nodiscard]] uint64_t get_hash() const;

            /// Calculates the offsets of the fields of the type, taking the alignment into account.
            /// Needed again when the type of a field has changed, for example because it got more fields itself. Throws if a field has no type.
            void calculate_offsets();

            /// Whether every field has a type, so that the type in its current configuration is a valid type definition.
            [[nodiscard]] bool are_fields_valid() const;

            /// Adds a field behind the existing ones, without an offset: `calculate_offsets` must follow when all fields are known. Throws if there is no type, or if the struct would contain itself.
            void declare_field(const cstring &field_name, const type_expression &type);

            /// The same, but also calculates the offset of the new field.
            void add_field(const cstring &field_name, const type_expression &type);

            variable_definition *find_field(const cstring &name);

            /// The name of an enum with this name, or nullptr if there is none.
            const enum_entry *find_enum_entry(const cstring &name) const;

            /// Makes this a generic type. The parameters are the placeholders for its generic parameters.
            void set_generic_parameters(const std::vector<std::shared_ptr<type_definition>> &parameters);

            /// Adds a copy of the function as a method of this type, and returns a pointer to that copy.
            function_definition *add_method(const function_definition &func);

            function_definition *find_method(const cstring &name);

            /// Finds all methods with the given name. There can be several if their parameter types differ. Constructors and the destructor do not count.
            std::vector<function_definition *> find_methods(const cstring &name);

            /// Finds all constructors, in the order of the source.
            std::vector<function_definition *> find_constructors();

            /// Finds the destructor. Returns nullptr if there is none.
            function_definition *find_destructor();

            /// Makes the type, including its methods, part of the module that stores it. Its path follows from the module and its name.
            void attach_to_module(module_definition &parent_module);

            /// Replaces the generic parameters of this type in a type that is used inside it, such as the type of a field. The arguments are in the order of `generics`.
            /// Gives an error if the modifiers cannot be combined, or if the number of arguments is wrong.
            [[nodiscard]] std::expected<type_expression, type_error> fill_in_generics(const type_expression &type, const std::vector<type_expression> &arguments) const;

            /// Creates an instance of this generic type without any contents. The arguments are in the order of `generics`, and are part of its name, such as `box<i32>`.
            [[nodiscard]] type_definition create_instance(const std::vector<type_expression> &arguments) const;

            /// Monomorphizes the type definition based on the provided types, which are in the order of `generics`. The generic type itself does not change.
            /// The methods still belong to the generic type, until the result is added to a module.
            /// A type in a field or signature of which the modifiers cannot be combined becomes invalid.
            std::expected<type_definition, generics_error> monomorphize(const std::vector<type_expression> &arguments) const;

            /// Creates a type definition for a primitive type. Throws for `nothing` and `unknown`.
            static type_definition get_for_primitive_type(primitive_types primitive_type);

            /// Creates a type definition for the struct with the given full path. The related node is the AST node of the struct, or nullptr if there is none.
            static type_definition create(const cstring &full_path, ast_node *related_node = nullptr);

            /// Creates `simd128<T>` or `simd256<T>`, of which `create_instance` gives the types with known elements. See /docs/compiler/parser/simd.md#types.
            static type_definition create_generic_simd_type(const cstring &name);

            /// Creates the placeholder for a generic parameter with the given name, such as `T`. It has no size of its own.
            static type_definition create_generic_parameter(const cstring &name);
    };
} // shade

#endif //SHADE_TYPE_INFORMATION_H
