//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_emitter.hpp"

#include <format>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/spelling.hpp>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "array_reference_emitter.hpp"
#include "calls/function_call_emitter.hpp"
#include "conversions/number_conversion_emitter.hpp"
#include "creation/first_value_emitter.hpp"
#include "creation/new_object_emitter.hpp"
#include "expressions/conditional_expression_emitter.hpp"
#include "expressions/moved_value_emitter.hpp"
#include "function_context.hpp"
#include "lifetimes/release_rules.hpp"
#include "places/this_emitter.hpp"
#include "texts/emitted_text.hpp"
#include "texts/text_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    reference_emitter::reference_emitter(function_context &context) : p_context(context) {
    }

    register_number reference_emitter::emit_conditional(const ast_node &node, const size_t level, const bool is_pointer, const bool has_owner) {
        const auto emit_branch = [&](const ast_node &branch) { return std::vector{emit_address(branch, level, is_pointer, has_owner)}; };

        return conditional_expression_emitter(p_context).emit_registers(node, {bytecode_type::address}, emit_branch).front();
    }

    bool reference_emitter::has_copied_branch(const ast_node &node) {
        const auto *const type = node.related_type_expression;

        if (type == nullptr || type_translator::get_address_level(*type) > 0) {
            return false;
        }

        const auto is_copied = [](const ast_node &branch) {
            //only a string can be null here, and then there still is a string
            if (type_checker::is_null(branch)) {
                return true;
            }

            const bool is_reference = branch.related_type_expression != nullptr && type_translator::get_address_level(*branch.related_type_expression) > 0;

            return is_reference || place_emitter::is_stored(branch) || (branch.type == ast_node_types::conditional_expression && has_copied_branch(branch));
        };

        return is_copied(node.get_argument_node(1)) || is_copied(node.get_argument_node(2));
    }

    register_number reference_emitter::emit_copied_value(const ast_node &node) {
        const auto &type = *node.related_type_expression;

        const auto write = [&](const register_number address) { first_value_emitter(p_context).emit(node, type, address); };

        //the copy shares its texts, so it must be released
        if (release_rules::needs_release(type)) {
            return p_context.scopes.emit_temporary(node, type, write);
        }

        const auto address = p_context.scopes.add_temporary(node, type);
        write(address);

        return address;
    }

    register_number reference_emitter::emit_existing(const ast_node &node, const size_t level) {
        const auto &type = *node.related_type_expression;
        const size_t value_level = type_translator::get_address_level(type);

        if (value_level > level || value_level + 1 < level) {
            throw compiler_exception(std::format("reference_emitter: the reference has another number of `{}`.", spelling::types::keyword_pointer));
        }

        if (node.type == ast_node_types::this_reference) {
            return this_emitter(p_context).emit();
        }

        if (node.type == ast_node_types::function_call) {
            return value_level == level ? *function_call_emitter(p_context).emit(node).value : p_context.places.emit(node);
        }

        const auto storage = p_context.places.emit_storage(node);

        return value_level == level ? p_context.builder.memory.load(bytecode_type::address, storage) : storage;
    }

    register_number reference_emitter::emit_new_object(const ast_node &node, const bool has_owner) {
        const auto &type = *node.related_type_expression;
        //this also refuses the types that are not supported yet
        type_translator::get_storage(type);
        const auto object = node.type == ast_node_types::alloc ? new_object_emitter(p_context).emit(node) : *function_call_emitter(p_context).emit(node).value;

        if (!has_owner) {
            p_context.scopes.add_temporary_object(node, type, object);
        }

        return object;
    }

    register_number reference_emitter::emit_raw_address(const ast_node &value) {
        const auto &type = *value.related_type_expression;

        if (type_translator::is_text(type.get_underlying_type())) {
            return text_emitter(p_context).emit_read(value).address;
        }

        if (type.is_array()) {
            return array_reference_emitter(p_context).emit(value).address;
        }

        if (type.type == nullptr || !type.type->is_integer()) {
            throw compiler_exception(std::format("reference_emitter: `{}{}...{}` can only have an integer, a string or an array.", spelling::types::keyword_pointer, spelling::groups::begin_group, spelling::groups::end_group));
        }

        const auto number = p_context.expressions.emit_register(value);

        return p_context.builder.conversions.integer_to_address(number_conversion_emitter(p_context).convert_to_i64(number, type));
    }

    register_number reference_emitter::emit_address(const ast_node &node, const size_t level, const bool is_pointer, const bool has_owner) {
        const bool is_new_reference = node.type != ast_node_types::null_value && node.type != ast_node_types::conditional_expression && (has_owner || !place_emitter::is_stored(node));

        if (is_new_reference && node.related_type_expression->is_dynamic_array()) {
            return array_reference_emitter(p_context).emit(node, has_owner).address;
        }

        switch (node.type) {
            case ast_node_types::null_value: return p_context.builder.constants.address(0);
            case ast_node_types::conditional_expression:
                if (has_copied_branch(node)) {
                    return emit_copied_value(node);
                }

                return emit_conditional(node, level, is_pointer, has_owner);
            case ast_node_types::array_alloc:
            case ast_node_types::lambda:
            case ast_node_types::move: throw compiler_exception(std::format("reference_emitter: a reference to a value of kind {} is not supported yet.", std::to_underlying(node.type)));
            default: break;
        }

        const auto &type = *node.related_type_expression;

        //an object has one owner, so it is always moved, also without `<-` after a `return`
        if (has_owner && place_emitter::is_stored(node)) {
            return moved_value_emitter(p_context).emit_owned_address(node);
        }

        if (node.type == ast_node_types::alloc || (node.type == ast_node_types::function_call && type.is_owned)) {
            return emit_new_object(node, has_owner);
        }

        if (node.type == ast_node_types::conversion && type.is_raw_address()) {
            return emit_raw_address(node.get_child_node(0));
        }

        if (node.type == ast_node_types::zero_value && type_translator::get_address_level(type) > 0) {
            return p_context.builder.constants.address(0);
        }

        //this also refuses the types that are not supported yet
        type_translator::get_storage(type);

        if (place_emitter::is_stored(node) || node.type == ast_node_types::function_call) {
            return emit_existing(node, level);
        }

        //a `ptr` cannot refer to a temporary number, so this is a literal with a raw address
        if (is_pointer && !type.is_array() && type.type->is_integer()) {
            return emit_raw_address(node);
        }

        return p_context.places.emit(node);
    }

    std::vector<register_number> reference_emitter::emit(const ast_node &node, const type_expression &target) {
        if (target.is_dynamic_array()) {
            const auto array = array_reference_emitter(p_context).emit(node, target.is_owned);

            return {array.address, array.length};
        }

        const auto address = emit_address(node, type_translator::get_address_level(target), target.is_ptr(), target.is_owned);

        if (type_translator::get_storage(target) != storage_kind::reference) {
            return {address};
        }

        return {address, emit_size(target)};
    }

    register_number reference_emitter::emit_size(const type_expression &reference) {
        if (reference.is_dynamic_array()) {
            throw compiler_exception("reference_emitter: the length of a dynamic array does not follow from its type.");
        }

        return p_context.builder.constants.integer(bytecode_type::i64, reference.get_underlying_type().get_size());
    }
} // shade
