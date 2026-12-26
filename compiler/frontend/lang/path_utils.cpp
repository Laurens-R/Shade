//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#include "path_utils.hpp"

#include <string>
#include <string_view>

namespace shade {
    static constexpr std::string_view separator = spelling::modules::module_separator;
    static constexpr std::string_view return_indicator = spelling::functions::func_return_type;
    /// Contains a separator at two positions, so only a search from the front finds the right one. Two separators without a name between them contain it too.
    static constexpr std::string_view several_separators = ":::";

    static std::string_view find_last_part_from_front(const std::string_view path) {
        const auto parts = path_utils::split(path);

        return parts.empty() ? path.substr(0, 0) : parts.back();
    }

    /// The last part of the path, which is the same as the last part that `split` gives. It is a view of the path.
    static std::string_view find_last_part(const std::string_view path) {
        if (path.contains(several_separators)) {
            return find_last_part_from_front(path);
        }

        const auto end = path.ends_with(separator) ? path.length() - separator.length() : path.length();
        auto remaining = path.substr(0, end);
        size_t generic_level = 0;

        while (!remaining.empty()) {
            if (remaining.ends_with(return_indicator)) {
                remaining.remove_suffix(return_indicator.length());
                continue;
            }

            if (generic_level == 0 && remaining.ends_with(separator)) {
                break;
            }

            if (remaining.ends_with(spelling::generics::generic_end)) {
                ++generic_level;
            } else if (remaining.ends_with(spelling::generics::generic_begin) && generic_level > 0) {
                --generic_level;
            }

            remaining.remove_suffix(1);
        }

        //a `>` without a `<`, as in `a::>`, does not end generic arguments
        return generic_level == 0 ? path.substr(remaining.length(), end - remaining.length()) : find_last_part_from_front(path);
    }

    cstring path_utils::remove_global_prefix(const cstring &path) {
        if (path.begins_with(spelling::modules::module_separator)) {
            return path.substring(2, path.length());
        }
        return path;
    }

    std::vector<std::string_view> path_utils::split(const std::string_view path) {
        std::vector<std::string_view> parts;
        size_t part_begin = 0;
        size_t generic_level = 0;
        size_t index = 0;

        const auto add_part = [&parts, path, &part_begin](const size_t part_end) {
            if (part_end > part_begin) {
                parts.push_back(path.substr(part_begin, part_end - part_begin));
            }
        };

        while (index < path.length()) {
            const auto remaining = path.substr(index);

            if (remaining.starts_with(return_indicator)) {
                //the `>` of a function type does not end the arguments
                index += return_indicator.length();
                continue;
            }

            if (generic_level == 0 && remaining.starts_with(separator)) {
                add_part(index);
                index += separator.length();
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

        add_part(path.length());

        return parts;
    }

    std::vector<cstring> path_utils::get_parts_from_path(const cstring &path) {
        std::vector<cstring> parts;

        for (const auto part : split(path.to_std_string_view())) {
            parts.emplace_back(part);
        }

        return parts;
    }

    cstring path_utils::get_path_from_parts(const std::vector<cstring> &parts) {
        bool first = true;
        cstring result = cstring::empty();

        for (const auto &part : parts) {
            if (first) {
                result += part;
                first = false;
                continue;
            }

            result += spelling::modules::module_separator;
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
        cstring final_parent_path = remove_global_prefix(parent_path);

        if (!final_parent_path.ends_with(spelling::modules::module_separator)) {
            final_parent_path += spelling::modules::module_separator;
        }

        return full_path.replace(final_parent_path, cstring::empty());
    }

    cstring path_utils::get_object_from_path(const cstring &full_path) {
        return cstring(find_last_part(full_path.to_std_string_view()));
    }

    cstring path_utils::get_parent_namespace_from_path(const cstring &full_path) {
        const auto path = full_path.to_std_string_view();
        const auto last_part = find_last_part(path);
        auto parent_path = path.substr(0, static_cast<size_t>(last_part.data() - path.data()));

        //an empty part is left out, and nearly no path has one
        if (parent_path.starts_with(separator) || parent_path.contains(several_separators)) {
            return get_path_from_parts(get_parts_from_path(cstring(parent_path)));
        }

        if (!parent_path.empty()) {
            parent_path.remove_suffix(separator.length());
        }

        return cstring(parent_path);
    }

    cstring path_utils::get_global_path() {
        return cstring::empty();
    }
} // shade
