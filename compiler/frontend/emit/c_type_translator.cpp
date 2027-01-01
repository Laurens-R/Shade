//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_type_translator.hpp"

#include <algorithm>

#include <shared/bytecode/bytecode_type.hpp>

#include "../compiler_exception.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"
#include "type_translator.hpp"

namespace shade {
    bool c_type_translator::add_values(const type_expression &type, std::optional<c_type> &found) {
        if (type_translator::get_storage(type) == storage_kind::in_memory) {
            //an array without elements cannot exist, so the elements count once
            if (type.is_array()) {
                return add_values(type.get_element_type(), found);
            }

            return std::ranges::all_of(type.type->fields, [&found](const variable_definition &field) { return add_values(field.type_declaration, found); });
        }

        const auto value_type = get_type(type).type;

        if ((value_type != c_type::f32 && value_type != c_type::f64) || (found && *found != value_type)) {
            return false;
        }

        found = value_type;

        return true;
    }

    c_value_type c_type_translator::get_type(const type_expression &written_type) {
        const auto type = type_checker::get_exchanged_type(written_type);
        const auto storage = type_translator::get_storage(type);

        //an array and a text are passed as their address, as in C. A function value is only possible as a field.
        if (storage == storage_kind::reference || storage == storage_kind::text || storage == storage_kind::function || type.is_array()) {
            return c_type::address;
        }

        if (storage == storage_kind::in_memory) {
            c_struct structure{.size = type.get_size(), .alignment = type.get_alignment()};
            std::optional<c_type> found;

            if (add_values(type, found)) {
                structure.floating_point_type = found;
            }

            return structure;
        }

        const bool is_signed = type_translator::is_signed(type);

        switch (type_translator::get_type(type)) {
            case bytecode_type::i8: return is_signed ? c_type::i8 : c_type::u8;
            case bytecode_type::i16: return is_signed ? c_type::i16 : c_type::u16;
            case bytecode_type::i32: return is_signed ? c_type::i32 : c_type::u32;
            case bytecode_type::i64: return is_signed ? c_type::i64 : c_type::u64;
            case bytecode_type::f32: return c_type::f32;
            case bytecode_type::f64: return c_type::f64;
            case bytecode_type::boolean: return c_type::boolean;
            case bytecode_type::address: return c_type::address;
            //C has no SIMD types
            default: break;
        }

        throw compiler_exception("c_type_translator: unknown type of a register.");
    }
} // shade
