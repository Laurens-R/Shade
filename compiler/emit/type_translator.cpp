//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "type_translator.hpp"

#include <algorithm>
#include <format>

#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    namespace {
        [[noreturn]] void throw_not_supported(const type_expression &type) {
            throw compiler_exception(std::format("type_translator: the type `{}` is not supported yet.", type.is_void() ? "void" : type.get_name().to_c_string()));
        }

        /// The type of a number or `bool`. For an enum, that of its values.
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

    storage_kind type_translator::get_storage(const type_expression &type) {
        std::vector<const type_definition *> checked_structs;

        return get_storage(type, checked_structs);
    }

    storage_kind type_translator::get_storage(const type_expression &type, std::vector<const type_definition *> &checked_structs) {
        if (type.is_function()) {
            throw_not_supported(type);
        }

        if (type.is_raw_address()) {
            return storage_kind::one_register;
        }

        //what a reference refers to does not have to be supported completely, because a struct can refer to itself
        if (type.type == nullptr || type.type->is_template() || (type.type->is_primitive && type.type->primitive_type == primitive_types::string)) {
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

            return storage_kind::in_memory;
        }

        return storage_kind::one_register;
    }

    bytecode_type type_translator::get_type(const type_expression &type) {
        if (get_storage(type) != storage_kind::one_register) {
            throw compiler_exception(std::format("type_translator: the type `{}` does not fit in one register.", type.get_name().to_c_string()));
        }

        if (type.is_ptr()) {
            return bytecode_type::address;
        }

        switch (get_primitive_type(*type.type)) {
            case primitive_types::boolean: return bytecode_type::boolean;
            case primitive_types::i8:
            case primitive_types::u8: return bytecode_type::i8;
            case primitive_types::i16:
            case primitive_types::u16: return bytecode_type::i16;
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
            case storage_kind::reference: return {bytecode_type::address, bytecode_type::i64};
            case storage_kind::in_memory: return {bytecode_type::address};
        }

        throw compiler_exception("type_translator: unknown kind of storage.");
    }

    bool type_translator::is_signed(const type_expression &type) {
        if (type.type == nullptr) {
            return false;
        }

        const auto primitive_type = get_primitive_type(*type.type);

        return primitive_type >= primitive_types::i8 && primitive_type <= primitive_types::i64;
    }

    size_t type_translator::get_address_level(const type_expression &type) {
        return type.is_ref ? 1 : type.pointer_count;
    }

    bool type_translator::has_result_in_memory(const function_definition &function) {
        return function.has_return_type && get_storage(function.return_type) == storage_kind::in_memory;
    }

    function_signature type_translator::get_signature(const function_definition &function) {
        function_signature signature;

        if (has_result_in_memory(function)) {
            signature.parameters.push_back(bytecode_type::address);
        } else if (function.has_return_type) {
            signature.results = get_register_types(function.return_type);
        }

        if (function.is_method) {
            signature.parameters.push_back(bytecode_type::address);
        }

        for (const auto &argument : function.arguments) {
            signature.parameters.append_range(get_register_types(argument.type));
        }

        return signature;
    }
} // shade
