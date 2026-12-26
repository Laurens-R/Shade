//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPILE_OPTIONS_HPP
#define SHADE_COMPILE_OPTIONS_HPP

#include <filesystem>

#include <shared/utils/cstring.hpp>

namespace shade {
    struct compile_options {
        /// Skips the optimizer, and adds the checks that the runtime only does in a debug build.
        bool is_debug_build = false;
        /// The name of the source for errors. It can be empty. `compile_from_path` uses the path instead.
        cstring source_name = cstring::empty();
        /// Where an import is looked for after the folder of its own file, also known as `$lib`. If it is empty, there is no such folder.
        std::filesystem::path import_folder;
        /// The folder of `$project` in an import. If it is empty, that is the folder of the main file.
        std::filesystem::path project_folder;
        /// Keeps the AST as text for `compiler::get_ast_text`.
        bool keeps_ast_text = false;
    };
} // shade

#endif //SHADE_COMPILE_OPTIONS_HPP
