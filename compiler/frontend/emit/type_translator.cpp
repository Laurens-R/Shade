//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "type_translator.hpp"

#include <algorithm>
#include <format>

#include <shared/bytecode/simd_shape.hpp>

#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/function_type.hpp"
#include "../meta/simd_type.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    namespace {
        [[noreturn]] void throw_not_supported(const type_expression &type) {
            throw compiler_exception(std::format("type_translator: the type `{}` is not supported yet.", type.is_void() ? "void" : type.get_name().to_c_string()));
        }

        /// The type of a number, `bool` or `char`. For an enum, that of its values.
        primitive_types get_primitive_type(const type_definition &type) {
            return type.is_enum ? type.enum_type : type.primitive_type;
        }
    }

    void type_translator::check_struct(const type_definition &type, std::vector<const type_definition *> &checked_structs) {
        if (std::ranges::contains(checked_structs, &type)) {
            return;
        }

        checked_structs.push_back(&type);

        for (const auto &field : type.fields) {
            get_storage(field.type_declaration, checked_structs);
        }
    }

    bool type_translator::is_text(const type_expression &type) {
        return !type.is_ref && !type.is_ptr() && !type.is_array() && !type.is_function() && type.type != nullptr && type.type->primitive_type == primitive_types::string;
    }

    storage_kind type_translator::get_storage(const type_expression &type) {
        std::vector<const type_definition *> checked_structs;

        return get_storage(type, checked_structs);
    }

    storage_kind type_translator::get_storage(const type_expression &type, std::vector<const type_definition *> &checked_structs) {
        if (type.is_function()) {
            return storage_kind::function;
        }

        if (type.is_raw_address()) {
            return storage_kind::one_register;
        }

        const bool has_function_elements = type.is_array() && type.function != nullptr;

        //what a reference refers to does not have to be supported completely, because a struct can refer to itself
        if (!has_function_elements && (type.type == nullptr || type.type->is_template())) {
            throw_not_supported(type);
        }

        if (type.is_ptr()) {
            return storage_kind::one_register;
        }

        if (type.is_ref) {
            //an owner also releases the value
            if (type.is_owned) {
                get_storage(type.is_array() ? type.get_element_type() : type.get_underlying_type(), checked_structs);
            }

            return storage_kind::reference;
        }

        if (type.is_array()) {
            get_storage(type.get_element_type(), checked_structs);

            return storage_kind::in_memory;
        }

        if (type.type->is_struct) {
            check_struct(*type.type, checked_structs);

            //an alias of a SIMD type is stored as that type
            return simd_type::find(*type.type) ? storage_kind::one_register : storage_kind::in_memory;
        }

        return is_text(type) ? storage_kind::text : storage_kind::one_register;
    }

    bytecode_type type_translator::get_type(const type_expression &type) {
        if (get_storage(type) != storage_kind::one_register) {
            throw compiler_exception(std::format("type_translator: the type `{}` does not fit in one register.", type.get_name().to_c_string()));
        }

        if (type.is_ptr()) {
            return bytecode_type::address;
        }

        if (const auto simd = simd_type::find(*type.type)) {
            return get_simd_type(get_type(type_checker::get_literal_type(type)), simd->get_size());
        }

        switch (get_primitive_type(*type.type)) {
            case primitive_types::boolean: return bytecode_type::boolean;
            case primitive_types::i8:
            case primitive_types::u8: return bytecode_type::i8;
            case primitive_types::i16:
            case primitive_types::u16: return bytecode_type::i16;
            case primitive_types::character:
            case primitive_types::i32:
            case primitive_types::u32: return bytecode_type::i32;
            case primitive_types::i64:
            case primitive_types::u64: return bytecode_type::i64;
            case primitive_types::f32: return bytecode_type::f32;
            case primitive_types::f64: return bytecode_type::f64;
            default: throw_not_supported(type);
        }
    }

    bytecode_type type_translator::get_value_type(const type_expression &type) {
        return get_type(type.get_underlying_type());
    }

    std::vector<bytecode_type> type_translator::get_register_types(const type_expression &type) {
        switch (get_storage(type)) {
            case storage_kind::one_register: return {get_type(type)};
            case storage_kind::reference:
            case storage_kind::text: return {bytecode_type::address, bytecode_type::i64};
            case storage_kind::function: return {bytecode_type::address, bytecode_type::address};
            case storage_kind::in_memory: return {bytecode_type::address};
        }

        throw compiler_exception("type_translator: unknown kind of storage.");
    }

    bool type_translator::is_signed(const type_expression &type) {
        if (type.type == nullptr) {
            return false;
        }

        const auto simd = simd_type::find(*type.type);
        const auto primitive_type = simd ? simd->get_element() : get_primitive_type(*type.type);

        return primitive_type >= primitive_types::i8 && primitive_type <= primitive_types::i64;
    }

    size_t type_translator::get_address_level(const type_expression &type) {
        if (type.is_function()) {
            return 0;
        }

        return type.is_ref ? 1 : type.pointer_count;
    }

    void type_translator::add_result(function_signature &signature, const type_expression &return_type) {
        if (has_result_in_memory(return_type)) {
            signature.parameters.push_back(bytecode_type::address);
        } else if (!return_type.is_void()) {
            signature.results = get_register_types(return_type);
        }
    }

    bool type_translator::has_result_in_memory(const function_definition &function) {
        return function.has_return_type && has_result_in_memory(function.return_type);
    }

    bool type_translator::has_result_in_memory(const type_expression &return_type) {
        return !return_type.is_void() && get_storage(return_type) == storage_kind::in_memory;
    }

    function_signature type_translator::get_signature(const function_definition &function) {
        function_signature signature;

        if (function.has_return_type) {
            add_result(signature, function.return_type);
        }

        if (function.is_lambda()) {
            signature.has_object = true;
        } else if (function.is_method) {
            signature.parameters.push_back(bytecode_type::address);
        }

        for (const auto &argument : function.arguments) {
            signature.parameters.append_range(get_register_types(argument.type));
        }

        return signature;
    }

    function_signature type_translator::get_signature(const function_type &function) {
        function_signature signature{.has_object = true};
        add_result(signature, function.return_type);

        for (const auto &type : function.parameter_types) {
            signature.parameters.append_range(get_register_types(type));
        }

        return signature;
    }
} // shade
