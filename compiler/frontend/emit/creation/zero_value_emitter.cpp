//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "zero_value_emitter.hpp"

#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_data.hpp>

#include "../../meta/function_definition.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../calls/argument_emitter.hpp"
#include "../function_context.hpp"
#include "../simd/simd_list_emitter.hpp"
#include "../type_translator.hpp"
#include "element_loop.hpp"
#include "field_value_emitter.hpp"

namespace shade {
    zero_value_emitter::zero_value_emitter(function_context &context) : p_context(context) {
    }

    void zero_value_emitter::emit_struct(const type_expression &type, const register_number address, const source_position &position) {
        if (type.type->find_constructors().empty()) {
            for (const auto &field : type.type->fields) {
                field_value_emitter(p_context).emit(field, address, position);
            }

            return;
        }

        const auto &constructor = p_context.zeros.get_constructor(type);
        std::vector<register_number> arguments = {address};
        argument_emitter(p_context).emit_defaults(constructor, arguments);
        p_context.set_position(position);
        p_context.builder.calls.call(p_context.numbers.get_function(constructor), arguments);
    }

    void zero_value_emitter::emit_array(const type_expression &type, const register_number address, const source_position &position) {
        const auto element_type = type.get_element_type();

        element_loop(p_context).emit(type.array_parts.front().size, [&](const register_number index) {
            emit_element(element_type, address, index, position);
        });
    }

    void zero_value_emitter::emit_element(const type_expression &element_type, const register_number address, const register_number index, const source_position &position) {
        p_context.scopes.open_pass();
        emit_in_memory(element_type, p_context.builder.constants.element_address(address, index, element_type.get_size()), position);
        p_context.scopes.close();
    }

    bool zero_value_emitter::is_nothing(const type_expression &type) const {
        return type.get_size() == 0 && !p_context.zeros.needs_constructor(type);
    }

    bool zero_value_emitter::is_cleared(const type_expression &type) const {
        return type.is_stored_by_address() || (!p_context.zeros.needs_constructor(type) && zero_values::is_all_zero(type));
    }

    void zero_value_emitter::emit_elements(const type_expression &element_type, const register_number address, const register_number length, const source_position &position) {
        auto &builder = p_context.builder;

        if (is_nothing(element_type)) {
            return;
        }

        if (is_cleared(element_type)) {
            builder.memory.clear_memory(address, builder.integers.multiply(length, builder.constants.integer(bytecode_type::i64, element_type.get_size())));
            return;
        }

        element_loop(p_context).emit([length] { return length; }, [&](const register_number index) { emit_element(element_type, address, index, position); });
    }

    register_number zero_value_emitter::emit(const type_expression &type, const source_position &position) {
        auto &constants = p_context.builder.constants;
        const auto value_type = type_translator::get_type(type);

        if (!is_cleared(type) && type.type->is_struct) {
            if (type.type->find_constructors().empty()) {
                return simd_list_emitter(p_context).emit_fields(type, nullptr);
            }

            const auto address = p_context.add_temporary(type);
            emit_struct(type, address, position);

            return p_context.builder.memory.load(value_type, address);
        }

        if (is_simd(value_type)) {
            return p_context.builder.simd.constant(value_type, simd_data::create_repeated_row(value_type, 0));
        }

        switch (value_type) {
            case bytecode_type::address: return constants.address(0);
            case bytecode_type::boolean: return constants.boolean(false);
            case bytecode_type::f32:
            case bytecode_type::f64: return constants.floating_point(value_type, 0);
            default: return constants.integer(value_type, type.type->is_enum ? type.type->enum_entries.front().value : 0);
        }
    }

    void zero_value_emitter::emit_in_memory(const type_expression &type, const register_number address, const source_position &position) {
        auto &builder = p_context.builder;

        if (type_translator::get_storage(type) == storage_kind::one_register) {
            builder.memory.store(address, emit(type, position));
            return;
        }

        if (is_nothing(type)) {
            return;
        }

        if (is_cleared(type)) {
            builder.memory.clear_memory(address, builder.constants.integer(bytecode_type::i64, type.get_size()));
            return;
        }

        if (type.is_array()) {
            emit_array(type, address, position);
        } else {
            emit_struct(type, address, position);
        }
    }
} // shade
