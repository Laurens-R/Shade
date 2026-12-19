//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_NAMESPACE_H
#define SHADE_NAMESPACE_H

#include <vector>

#include "../../shared/utils/cstring.hpp"
#include "../lexer/language_token.hpp"
#include "spelling.hpp"

namespace shade {
    class path_utils {
        public:
            static cstring remove_global_prefix(const cstring &path);

            static std::vector<cstring> get_parts_from_path(const cstring &path) {
                return path.split(spelling::modules::module_seperator);
            }

            static cstring get_path_from_parts(const std::vector<cstring> &parts);

            /// The path that is written in the given tokens, including the first and the last one.
            static cstring get_path_from_tokens(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index);

            static bool is_part_of(const cstring &full_path, const cstring &begin);

            static cstring get_relative_path(const cstring &full_path, const cstring &parent_path);

            static cstring get_object_from_path(const cstring &full_path);

            static cstring get_parent_namespace_from_path(const cstring & full_path);

            static cstring get_global_path();
    };
}

#endif //SHADE_NAMESPACE_H
