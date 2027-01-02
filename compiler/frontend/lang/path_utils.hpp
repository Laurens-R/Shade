//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_NAMESPACE_H
#define SHADE_NAMESPACE_H

#include <cstddef>
#include <vector>

#include <shared/spelling.hpp>

#include "../../../shared/utils/cstring.hpp"
#include "../lexer/language_token.hpp"

namespace shade {
    class path_utils {
        public:
            static cstring remove_global_prefix(const cstring &path);

            /// The parts of a path, as views of that path. A `::` inside the generic arguments of a type does not divide the path. An empty part is left out.
            static std::vector<std::string_view> split(std::string_view path);

            /// The same as `split`, but with texts of their own.
            static std::vector<cstring> get_parts_from_path(const cstring &path);

            static cstring get_path_from_parts(const std::vector<cstring> &parts);

            /// The path that is written in the given tokens, including the first and the last one.
            static cstring get_path_from_tokens(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index);

            static bool is_part_of(const cstring &full_path, const cstring &begin);

            static cstring get_relative_path(const cstring &full_path, const cstring &parent_path);

            static cstring get_object_from_path(const cstring &full_path);

            static cstring get_parent_namespace_from_path(const cstring &full_path);

            static cstring get_global_path();
    };
} // shade

#endif //SHADE_NAMESPACE_H
