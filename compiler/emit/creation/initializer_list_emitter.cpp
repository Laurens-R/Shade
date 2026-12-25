//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "initializer_list_emitter.hpp"

#include <cstddef>
#include <format>
#include <unordered_set>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lang/spelling.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "field_value_emitter.hpp"
#include "first_value_emitter.hpp"

namespace shade {
    initializer_list_emitter::initializer_list_emitter(function_context &context) : p_context(context) {
    }

    void initializer_list_emitter::emit_written_fields(const ast_node &node, const type_expression &type, const register_number address, const std::function<void(const variable_definition &, const source_position &)> &after_field) {
        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            const auto &assignment = node.get_argument_node(index);
            const auto &name = assignment.get_child_node(0).value;
            const auto *const field = type.type->find_field(name);

            if (field == nullptr) {
                throw compiler_exception(std::format("initializer_list_emitter: `{}` is not a field.", name.to_c_string()));
            }

            const auto field_address = p_context.builder.constants.offset_address(address, field->offset);

            if (assignment.value == spelling::variables::move_assignment) {
                moved_value_emitter(p_context).emit(assignment.get_child_node(1), field->type_declaration, field_address);
            } else {
                first_value_emitter(p_context).emit(assignment.get_child_node(1), field->type_declaration, field_address);
            }

            if (after_field) {
                const auto &token = *assignment.get_child_node(1).token;
                after_field(*field, function_context::get_position(token));
            }
        }
    }

    void initializer_list_emitter::emit(const ast_node &node, const type_expression &type, const register_number address, const std::function<void(const variable_definition &, const source_position &)> &after_field) {
        std::unordered_set<const variable_definition *> written_fields;

        emit_written_fields(node, type, address, [&](const variable_definition &field, const source_position &position) {
            written_fields.insert(&field);

            if (after_field) {
                after_field(field, position);
            }
        });

        const source_position position = function_context::get_position(*node.token);

        for (const auto &field : type.type->fields) {
            if (written_fields.contains(&field)) {
                continue;
            }

            field_value_emitter(p_context).emit(field, address, position);

            if (after_field) {
                after_field(field, position);
            }
        }
    }
} // shade
