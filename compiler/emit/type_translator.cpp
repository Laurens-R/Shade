//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "type_translator.hpp"

#include <format>

#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    bytecode_type type_translator::get_type(const type_expression &type) {
        if (!type.is_void() && !type.is_stored_by_address() && !type.is_array() && type.type->is_primitive) {
            switch (type.type->primitive_type) {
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
                default: break;
            }
        }

        throw compiler_exception(std::format("type_translator: the type `{}` is not supported yet.", type.is_void() ? "void" : type.get_name().to_c_string()));
    }

    bool type_translator::is_signed(const type_expression &type) {
        return type.type != nullptr && type.type->is_signed_integer();
    }

    function_signature type_translator::get_signature(const function_definition &function) {
        function_signature signature;

        for (const auto &argument : function.arguments) {
            signature.parameters.push_back(get_type(argument.type));
        }

        if (function.has_return_type) {
            signature.results.push_back(get_type(function.return_type));
        }

        return signature;
    }
} // shade
