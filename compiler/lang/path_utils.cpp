//
// Created by Laurens Ruijtenberg on 14/09/2026.
//
#include "path_utils.hpp"

#include <string>
#include <string_view>

namespace shade {
    cstring path_utils::remove_global_prefix(const cstring &path) {
        if (path.begins_with(spelling::modules::module_seperator)) {
            auto path_length = path.length();
            return path.substring(2, path.length());
        }
        return path;
    }

    std::vector<cstring> path_utils::get_parts_from_path(const cstring &path) {
        constexpr std::string_view CONST_SEPARATOR = spelling::modules::module_seperator;
        constexpr std::string_view CONST_RETURN_INDICATOR = spelling::functions::func_return_type;

        const std::string_view text = path.to_std_string_view();
        std::vector<cstring> parts;
        size_t part_begin = 0;
        size_t generic_level = 0;

        const auto add_part = [&parts, &text, &part_begin](const size_t part_end) {
            if (part_end > part_begin) {
                parts.emplace_back(std::string(text.substr(part_begin, part_end - part_begin)));
            }
        };

        size_t index = 0;
        while (index < text.length()) {
            const auto remaining = text.substr(index);
            if (remaining.starts_with(CONST_RETURN_INDICATOR)) {
                //the `>` of a function type does not end the arguments
                index += CONST_RETURN_INDICATOR.length();
                continue;
            }

            if (generic_level == 0 && remaining.starts_with(CONST_SEPARATOR)) {
                add_part(index);
                index += CONST_SEPARATOR.length();
                part_begin = index;
                continue;
            }

            if (remaining.starts_with(spelling::generics::generic_begin)) {
                ++generic_level;
            } else if (remaining.starts_with(spelling::generics::generic_end) && generic_level > 0) {
                --generic_level;
            }
            ++index;
        }

        add_part(text.length());
        return parts;
    }

    cstring path_utils::get_path_from_parts(const std::vector<cstring> &parts) {
        bool first = true;
        cstring result = cstring::empty();
        for (auto &part: parts) {
            if (first) {
                result += part;
                first = false;
                continue;
            }

            result += (cstring(spelling::modules::module_seperator));
            result += part;
        }

        return result;
    }

    cstring path_utils::get_path_from_tokens(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        cstring result = cstring::empty();
        for (size_t token_index = from_token_index; token_index <= to_token_index; ++token_index) {
            result += tokens[token_index].text;
        }

        return result;
    }

    bool path_utils::is_part_of(const cstring &full_path, const cstring &begin) {
        return full_path.begins_with(begin);
    }

    cstring path_utils::get_relative_path(const cstring &full_path, const cstring &parent_path) {
        cstring final_parent_path = parent_path;

        final_parent_path = remove_global_prefix(final_parent_path);

        if (!final_parent_path.ends_with(spelling::modules::module_seperator)) {
            final_parent_path = final_parent_path + spelling::modules::module_seperator;
        }
        return full_path.replace(final_parent_path, cstring::empty());
    }

    cstring path_utils::get_object_from_path(const cstring &full_path) {
        auto parts = get_parts_from_path(full_path);

        if (!parts.empty()) {
            return parts.back();
        }

        return cstring::empty();
    }

    cstring path_utils::get_parent_namespace_from_path(const cstring &full_path) {
        auto path_parts = get_parts_from_path(full_path);

        if (path_parts.size() <= 1) {
            return cstring::empty();
        }

        path_parts.pop_back();
        return get_path_from_parts(path_parts);
    }

    cstring path_utils::get_global_path() {
        return cstring::empty();
    }
}
