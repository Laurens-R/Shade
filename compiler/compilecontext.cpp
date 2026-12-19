//
// Created by laure on 11/09/2026.
//

#include "compilecontext.hpp"

#include <format>
#include <string_view>

namespace shade {

    const std::vector<diagnostic>& compile_context::get_errors() const {
        return _errors;
    }

    const std::vector<diagnostic>& compile_context::get_warnings() const {
        return _warnings;
    }

    const std::vector<diagnostic>& compile_context::get_information() const {
        return _information;
    }

    const std::vector<diagnostic>& compile_context::get_debug_messages() const {
        return _debug_messages;
    }

    const std::vector<cstring>& compile_context::get_lookup_paths() const {
        return _lookup_paths;
    }

    program_structure & compile_context::get_program_structure()
    {
        return _types;
    }

    const std::optional<generic_use>& compile_context::get_generic_use() const {
        return _generic_use;
    }

    void compile_context::set_generic_use(const std::optional<generic_use>& use) {
        _generic_use = use;
    }

    source_position compile_context::get_position_of_use(const language_token& token) const {
        return _generic_use ? _generic_use->position : source_position{token.line, token.column};
    }

    void compile_context::log_error(const size_t line, const size_t column, const cstring& message) {
        if (_generic_use) {
            std::string_view reason = message.to_std_string_view();
            if (reason.ends_with('.')) {
                reason.remove_suffix(1);
            }

            const auto text = std::format("`{}` cannot be used: {} ({}:{}).", _generic_use->name.to_c_string(), reason, line, column);
            _errors.push_back(diagnostic(_generic_use->position.line, _generic_use->position.column, cstring(text)));
            return;
        }

        _errors.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_warning(const size_t line, const size_t column, const cstring& message) {
        _warnings.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_information(const size_t line, const size_t column, const cstring& message) {
        _information.push_back(diagnostic(line, column, message));
    }

    void compile_context::log_debug(const size_t line, const size_t column, const cstring& message) {
        _debug_messages.push_back(diagnostic(line, column, message));
    }

    void compile_context::add_lookup_path(const cstring& path) {
        _lookup_paths.push_back(path);
    }
}
