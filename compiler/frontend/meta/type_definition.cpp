//
// Created by laure on 11/09/2026.
//

#include "type_definition.hpp"

#include <algorithm>
#include <string_view>

#include <vendor/xxhash/xxhash.hpp>

#include <shared/spelling.hpp>

#include "../../../shared/utils/dense_enum_map.hpp"
#include "../compiler_exception.hpp"
#include "../lang/path_utils.hpp"

#include "attribute_kind.hpp"
#include "function_kind.hpp"
#include "module_definition.hpp"
#include "simd_type.hpp"

namespace shade {
    bool type_definition::is_template() const {
        const bool is_in_generic_code = generated_from && generated_from->surrounding_function != nullptr && generated_from->surrounding_function->is_generic();
        return is_generic_type || is_in_generic_code;
    }

    bool type_definition::is_lambda() const {
        return generated_from && generated_from->kind == generated_kind::lambda;
    }

    bool type_definition::has_preserve_attribute() const {
        return std::ranges::contains(attributes, attribute_kind::preserve, &attribute_instance::kind);
    }

    size_t type_definition::get_size() const {
        if (is_primitive) {
            switch (primitive_type) {
                case primitive_types::i8:
                case primitive_types::u8:
                case primitive_types::boolean:
                    return sizeof(uint8_t);
                case primitive_types::i16:
                case primitive_types::u16:
                    return sizeof(uint16_t);
                case primitive_types::i32:
                case primitive_types::u32:
                case primitive_types::f32:
                case primitive_types::character:
                    return sizeof(uint32_t);
                case primitive_types::i64:
                case primitive_types::u64:
                case primitive_types::f64:
                    return sizeof(uint64_t);
                case primitive_types::string:
                    return address_with_length_size;
                case primitive_types::simd:
                    return simd_type::get_size(*this);
                case primitive_types::nothing:
                case primitive_types::unknown:
                default:
                    return 0;
            }
        }

        if (p_known_layout) {
            return p_known_layout->size;
        }

        if (is_struct) {
            //the stored offsets are not used: they are outdated if the type of a field got more fields itself
            size_t end_of_fields = 0;

            for (const auto &field : fields) {
                end_of_fields = add_sizes(get_aligned_offset(end_of_fields, field.type_declaration.get_alignment()), field.type_declaration.get_size());
            }

            //the size is rounded up, so that the next struct in an array is aligned as well
            return get_aligned_offset(end_of_fields, get_alignment());
        }

        if (is_enum) {
            return get_for_primitive_type(enum_type).get_size();
        }

        return 0;
    }

    size_t type_definition::get_alignment() const {
        if (is_primitive && primitive_type == primitive_types::string) {
            return address_size;
        }

        if (is_primitive && primitive_type == primitive_types::simd) {
            return simd_type::alignment;
        }

        if (p_known_layout) {
            return p_known_layout->alignment;
        }

        if (original_type) {
            return original_type->get_alignment();
        }

        if (is_struct) {
            size_t largest_alignment = 1;

            for (const auto &field : fields) {
                largest_alignment = std::max(largest_alignment, field.type_declaration.get_alignment());
            }

            return largest_alignment;
        }

        //a type without a size, such as a generic parameter, can be placed anywhere
        return std::max<size_t>(get_size(), 1);
    }

    bool type_definition::are_contents_known() const {
        if (!p_are_contents_known) {
            p_are_contents_known = !is_struct || (are_fields_known && std::ranges::all_of(fields, [](const variable_definition &field) {
                const auto &type = field.type_declaration;

                return type.type == nullptr || type.is_stored_by_address() || type.type->are_contents_known();
            }));
        }

        return p_are_contents_known;
    }

    bool type_definition::contains_by_value(const type_definition &other) const {
        std::vector<const type_definition *> visited_structs;

        return contains_by_value(other, visited_structs);
    }

    bool type_definition::contains_by_value(const type_definition &other, std::vector<const type_definition *> &visited_structs) const {
        if (this == &other) {
            return true;
        }

        //if everything in this struct is known, it cannot contain a struct of which the fields are still being parsed
        if (fields.empty() || (other.is_struct && !other.are_fields_known && are_contents_known()) || std::ranges::contains(visited_structs, this)) {
            return false;
        }

        visited_structs.push_back(this);

        return std::ranges::any_of(fields, [&other, &visited_structs](const variable_definition &field) {
            const auto &type = field.type_declaration;

            return type.type != nullptr && !type.is_stored_by_address() && type.type->contains_by_value(other, visited_structs);
        });
    }

    bool type_definition::contains_string() const {
        if (p_known_layout) {
            return p_known_layout->contains_string;
        }

        return primitive_type == primitive_types::string || std::ranges::any_of(fields, &type_expression::contains_string, &variable_definition::type_declaration);
    }

    bool type_definition::contains_fixed_array() const {
        if (p_known_layout) {
            return p_known_layout->contains_fixed_array;
        }

        return std::ranges::any_of(fields, &type_expression::contains_fixed_array, &variable_definition::type_declaration);
    }

    bool type_definition::have_fields_valid_sizes() const {
        if (p_known_layout) {
            return p_known_layout->are_fields_valid;
        }

        return std::ranges::all_of(fields, &type_expression::has_valid_size, &variable_definition::type_declaration);
    }

    void type_definition::set_layout_known() {
        layout = layout_state::known;

        if (is_struct) {
            p_known_layout = known_layout{.size = get_size(), .alignment = get_alignment(), .contains_string = contains_string(), .contains_fixed_array = contains_fixed_array(), .are_fields_valid = have_fields_valid_sizes()};
        }
    }

    uint64_t type_definition::get_hash() const {
        const cstring path = full_path;

        if (path.is_empty()) {
            throw compiler_exception("get_hash: provided path was null or empty. A field must have a full path.");
        }

        return xxh::xxhash<64>(path.to_c_string(), path.length());
    }

    void type_definition::calculate_offsets() {
        if (!are_fields_valid()) {
            throw compiler_exception("calculate_offsets: a field has no type.");
        }

        for (size_t index = 0; index < fields.size(); ++index) {
            variable_definition::set_offset(fields, index);
        }
    }

    void type_definition::declare_field(const cstring &field_name, const type_expression &type) {
        if (type.is_void() && type.is_valid) {
            throw compiler_exception("declare_field: provided type was null.");
        }

        //the size of such a struct is infinite
        if (type.contains_by_value(*this)) {
            throw compiler_exception("declare_field: a struct cannot contain itself.");
        }

        fields.push_back({.name = field_name, .type_declaration = type, .index = fields.size()});
    }

    void type_definition::add_field(const cstring &field_name, const type_expression &type) {
        declare_field(field_name, type);
        variable_definition::set_offset(fields, fields.size() - 1);
    }

    const enum_entry *type_definition::find_enum_entry(const cstring &name) const {
        return p_enum_entry_names.find(enum_entries, name);
    }

    variable_definition *type_definition::find_field(const cstring &name) {
        return p_field_names.find(fields, name);
    }

    void type_definition::set_generic_parameters(const std::vector<std::shared_ptr<type_definition>> &parameters) {
        generic_parameters = parameters;
        generics.clear();

        for (const auto &parameter : generic_parameters) {
            generics.push_back(parameter->name);
        }

        is_generic_type = !generics.empty();
    }

    function_definition *type_definition::add_method(const function_definition &func) {
        methods.push_back(func);
        attach_method(methods.back());

        return &methods.back();
    }

    void type_definition::attach_method(function_definition &method) {
        method.is_method = true;
        method.related_type = this;
        method.related_module = related_module;
        method.parent_path = full_path;
        method.full_path = full_path + spelling::modules::module_separator + method.name;
    }

    void type_definition::attach_to_module(module_definition &parent_module) {
        related_module = &parent_module;
        module_path = parent_module.full_path;
        full_path = path_utils::remove_global_prefix(module_path + spelling::modules::module_separator + name);

        //a copied type still has the methods of the original
        for (auto &method : methods) {
            attach_method(method);
        }
    }

    function_definition *type_definition::find_method(const cstring &name) {
        const auto found_methods = find_methods(name);
        return found_methods.empty() ? nullptr : found_methods.front();
    }

    std::vector<function_definition *> type_definition::find_methods(const cstring &name) {
        return p_method_names.find_all(methods, name, [](const function_definition &method) { return method.kind == function_kind::function; });
    }

    std::vector<function_definition *> type_definition::find_constructors() {
        std::vector<function_definition *> constructors;

        for (auto &method : methods) {
            if (method.kind == function_kind::constructor) {
                constructors.push_back(&method);
            }
        }

        return constructors;
    }

    function_definition *type_definition::find_destructor() {
        const auto found_method = std::ranges::find(methods, function_kind::destructor, &function_definition::kind);
        return found_method == methods.end() ? nullptr : &*found_method;
    }

    bool type_definition::are_fields_valid() const {
        for (const auto &field : fields) {
            if (field.type_declaration.is_void() && field.type_declaration.is_valid) {
                return false;
            }
        }
        return true;
    }

    std::expected<type_expression, type_error> type_definition::fill_in_generics(const type_expression &type, const std::vector<type_expression> &arguments) const {
        return type.fill_in_generics(generics, arguments);
    }

    type_definition type_definition::create_instance(const std::vector<type_expression> &arguments) const {
        type_definition instance;
        instance.generic_type = this;
        instance.generic_arguments = arguments;
        instance.is_primitive = is_primitive;
        instance.primitive_type = primitive_type;
        instance.is_struct = is_struct;
        instance.is_private = is_private;
        instance.attributes = attributes;
        instance.related_node = related_node;
        instance.related_module = related_module;
        instance.related_token_capture = related_token_capture;
        instance.name_position = name_position;
        instance.range = range;

        //every argument is part of the name, because each combination of arguments is a different type
        type_expression written_type;
        written_type.type = const_cast<type_definition *>(this);
        written_type.generic_arguments = arguments;
        instance.full_path = written_type.get_name();
        instance.name = path_utils::get_object_from_path(instance.full_path);
        instance.module_path = module_path;
        instance.origin = {.name = instance.full_path};

        return instance;
    }

    std::expected<type_definition, generics_error> type_definition::monomorphize(const std::vector<type_expression> &arguments) const {
        if (generics.empty()) {
            return std::unexpected(generics_error::not_a_generic_type);
        }

        if (generics.size() != arguments.size()) {
            return std::unexpected(generics_error::generic_count_mismatch);
        }

        if (!are_fields_valid()) {
            return std::unexpected(generics_error::incomplete_type);
        }

        if (std::ranges::any_of(arguments, &type_expression::is_void)) {
            return std::unexpected(generics_error::target_type_does_not_exist);
        }

        const auto fill_in = [this, &arguments](const type_expression &type) {
            return fill_in_generics(type, arguments);
        };

        type_definition new_type = create_instance(arguments);

        new_type.fields = fields;

        for (auto &field : new_type.fields) {
            field.type_declaration.replace_with(fill_in(field.type_declaration));
        }

        for (const auto &method : methods) {
            new_type.methods.push_back(method.create_with_types(fill_in));
        }

        new_type.calculate_offsets();

        return new_type;
    }

    type_definition type_definition::get_for_primitive_type(const primitive_types primitive_type) {
        if (primitive_type == primitive_types::nothing || primitive_type == primitive_types::unknown) {
            throw compiler_exception("Tried to get primitive type for nothing or unknown.");
        }

        static constexpr auto typemap = make_map<primitive_types, std::string_view>({
            {primitive_types::u8, spelling::types::unsigned_int_8},
            {primitive_types::u16, spelling::types::unsigned_int_16},
            {primitive_types::u32, spelling::types::unsigned_int_32},
            {primitive_types::u64, spelling::types::unsigned_int_64},
            {primitive_types::i8, spelling::types::signed_int_8},
            {primitive_types::i16, spelling::types::signed_int_16},
            {primitive_types::i32, spelling::types::signed_int_32},
            {primitive_types::i64, spelling::types::signed_int_64},
            {primitive_types::f32, spelling::types::float_32},
            {primitive_types::f64, spelling::types::float_64},
            {primitive_types::character, spelling::types::character},
            {primitive_types::string, spelling::types::keyword_string},
            {primitive_types::boolean, spelling::types::boolean}
        });

        type_definition result = {};
        result.is_primitive = true;
        result.primitive_type = primitive_type;
        result.name = typemap[primitive_type];
        result.module_path = path_utils::get_global_path() + cstring::empty();
        result.full_path = result.name;

        return result;
    }

    type_definition type_definition::create_generic_simd_type(const cstring &name) {
        type_definition result;

        result.is_primitive = true;
        result.primitive_type = primitive_types::simd;
        result.name = name;
        result.full_path = name;
        result.generic_parameter_count = 1;
        result.set_generic_parameters({std::make_shared<type_definition>(create_generic_parameter("T"))});

        return result;
    }

    type_definition type_definition::create(const cstring &full_path, ast_node *related_node) {
        type_definition result;

        result.name = path_utils::get_object_from_path(full_path);
        result.full_path = full_path;
        result.module_path = path_utils::get_parent_namespace_from_path(full_path);
        result.is_struct = true;
        result.related_node = related_node;

        return result;
    }

    type_definition type_definition::create_generic_parameter(const cstring &name) {
        type_definition result;

        result.name = name;
        result.full_path = name;
        result.is_generic_type = true;

        return result;
    }
} // shade
