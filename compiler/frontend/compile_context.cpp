//
// Created by laure on 11/09/2026.
//

#include "compile_context.hpp"

#include <format>
#include <string_view>

namespace shade {
    const std::vector<diagnostic> &compile_context::get_errors() const {
        return p_errors;
    }

    const std::vector<diagnostic> &compile_context::get_warnings() const {
        return p_warnings;
    }

    const std::vector<diagnostic> &compile_context::get_information() const {
        return p_information;
    }

    const std::vector<diagnostic> &compile_context::get_debug_messages() const {
        return p_debug_messages;
    }

    source_table &compile_context::get_source_table() {
        return p_source_table;
    }

    program_structure &compile_context::get_program_structure() {
        return p_program_structure;
    }

    const std::optional<generic_use> &compile_context::get_generic_use() const {
        return p_generic_use;
    }

    void compile_context::set_generic_use(const std::optional<generic_use> &use) {
        p_generic_use = use;
    }

    source_position compile_context::get_position_of_use(const language_token &token) const {
        return p_generic_use ? p_generic_use->position : token.position;
    }

    void compile_context::log_error(const source_position &position, const cstring &message) {
        if (p_generic_use) {
            std::string_view reason = message.to_std_string_view();

            if (reason.ends_with('.')) {
                reason.remove_suffix(1);
            }

            const auto &file = p_source_table.get_file_name(p_generic_use->position);
            const bool is_in_other_file = p_source_table.get_file(position) != p_source_table.get_file(p_generic_use->position);
            const auto other_file = is_in_other_file ? std::format("{}:", p_source_table.get_file_name(position).to_std_string_view()) : "";
            const auto text = std::format("`{}` cannot be used: {} ({}{}:{}).", p_generic_use->name.to_c_string(), reason, other_file, position.line, position.column);
            p_errors.push_back(diagnostic(file, p_generic_use->position, cstring(text), position_in_instance{.instance = p_generic_use->definition, .position = position}));
            return;
        }

        p_errors.push_back(diagnostic(p_source_table.get_file_name(position), position, message));
    }

    void compile_context::log_warning(const source_position &position, const cstring &message) {
        p_warnings.push_back(diagnostic(p_source_table.get_file_name(position), position, message));
    }

    void compile_context::log_information(const source_position &position, const cstring &message) {
        p_information.push_back(diagnostic(p_source_table.get_file_name(position), position, message));
    }

    void compile_context::log_debug(const source_position &position, const cstring &message) {
        p_debug_messages.push_back(diagnostic(p_source_table.get_file_name(position), position, message));
    }
} // shade
