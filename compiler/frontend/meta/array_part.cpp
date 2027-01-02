//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include "array_part.hpp"

#include <format>
#include <optional>
#include <string>

#include <shared/spelling.hpp>

#include "../ast/ast_node.hpp"

#include "constant_evaluator.hpp"
#include "type_definition.hpp"
#include "type_expression.hpp"

namespace shade {
    namespace {
        /// The calculation in a fixed form: the types with their full path, and parentheses around every operation.
        std::string get_calculation_name(const ast_node &node) {
            //the type of a value can be unknown until the generic arguments are known
            if (node.type == ast_node_types::sizeof_statement) {
                return std::format("{}{}{}{}", spelling::functions::keyword_sizeof, spelling::groups::begin_group, node.measured_type != nullptr ? node.measured_type->get_name().to_std_string() : "?", spelling::groups::end_group);
            }

            if (node.type == ast_node_types::conversion && node.related_type_expression != nullptr) {
                return std::format("{}{}{}{}", node.related_type_expression->get_name().to_std_string_view(), spelling::groups::begin_group, get_calculation_name(node.get_child_node(0)), spelling::groups::end_group);
            }

            if (node.type == ast_node_types::enum_value && node.related_type != nullptr) {
                return std::format("{}{}{}", node.related_type->full_path.to_std_string_view(), spelling::modules::module_separator, node.value.to_std_string_view());
            }

            if (node.type != ast_node_types::operation) {
                return node.value.to_std_string();
            }

            const auto right = get_calculation_name(node.get_child_node(1));

            if (node.is_unary_operation) {
                return std::format("{}{}{}{}", spelling::groups::begin_group, node.value.to_std_string_view(), right, spelling::groups::end_group);
            }

            return std::format("{}{} {} {}{}", spelling::groups::begin_group, get_calculation_name(node.get_child_node(0)), node.value.to_std_string_view(), right, spelling::groups::end_group);
        }

        /// Whether the size of the type is certain without creating instances or determining layouts.
        bool is_size_known(const type_expression &type) {
            if (type.is_stored_by_address()) {
                return true;
            }

            //a generic struct with arguments has no instance yet
            if (type.has_generic_parameter() || !type.generic_arguments.empty()) {
                return false;
            }

            const bool is_layout_known = type.type == nullptr || !type.type->is_struct || type.type->layout == layout_state::known;

            return is_layout_known && type.has_valid_size();
        }
    }

    cstring array_part::get_name() const {
        if (calculation != nullptr) {
            return cstring(std::format("{}{}{}", spelling::types::array_index_begin, get_calculation_name(*calculation), spelling::types::array_index_end));
        }

        return is_dynamic ? cstring(spelling::types::dynamic_array) : cstring(std::format("{}{}{}", spelling::types::array_index_begin, size, spelling::types::array_index_end));
    }

    std::expected<array_part, type_error> array_part::fill_in_generics(const std::vector<cstring> &parameter_names, const std::vector<type_expression> &arguments) const {
        if (calculation == nullptr) {
            return *this;
        }

        auto filled_in_calculation = calculation->create_deep_copy();
        std::optional<type_error> error;
        bool can_calculate = true;

        constant_evaluator::for_each_size(filled_in_calculation, [&parameter_names, &arguments, &error, &can_calculate](ast_node &size) {
            const auto type = size.measured_type->fill_in_generics(parameter_names, arguments);

            if (!type) {
                error = type.error();
                return;
            }

            size.measured_type = std::make_shared<type_expression>(*type);
            can_calculate = can_calculate && is_size_known(*type);
        });

        if (error) {
            return std::unexpected(*error);
        }

        //an error is reported where the instance is used, see instance_parser::use_instances
        if (can_calculate) {
            const auto filled_in_size = constant_evaluator::evaluate_integer(filled_in_calculation);

            if (filled_in_size && *filled_in_size >= 1) {
                return array_part{.size = static_cast<uint64_t>(*filled_in_size)};
            }
        }

        return array_part{.calculation = std::make_shared<const ast_node>(std::move(filled_in_calculation))};
    }

    bool array_part::operator==(const array_part &other) const {
        if ((calculation == nullptr) != (other.calculation == nullptr)) {
            return false;
        }

        if (calculation != nullptr) {
            return get_name() == other.get_name();
        }

        return size == other.size && is_dynamic == other.is_dynamic;
    }
} // shade
