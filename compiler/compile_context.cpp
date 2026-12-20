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

    const std::vector<cstring> &compile_context::get_lookup_paths() const {
        return p_lookup_paths;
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
        return p_generic_use ? p_generic_use->position : source_position{token.line, token.column};
    }

    void compile_context::log_error(const size_t line, const size_t column, const cstring &message) {
        if (p_generic_use) {
            std::string_view reason = message.to_std_string_view();

            if (reason.ends_with('.')) {
                reason.remove_suffix(1);
            }

            const auto text = std::format("`{}` cannot be used: {} ({}:{}).", p_generic_use->name.to_c_string(), reason, line, column);
            p_errors.push_back(diagnostic(p_generic_use->position.line, p_generic_use->position.column, cstring(text), position_in_instance{.instance = p_generic_use->definition, .position = {line, column}}));
            return;
        }

        p_errors.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_warning(const size_t line, const size_t column, const cstring &message) {
        p_warnings.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_information(const size_t line, const size_t column, const cstring &message) {
        p_information.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_debug(const size_t line, const size_t column, const cstring &message) {
        p_debug_messages.push_back(diagnostic(line, column, message));
    }

    void compile_context::add_lookup_path(const cstring &path) {
        p_lookup_paths.push_back(path);
    }
} // shade
