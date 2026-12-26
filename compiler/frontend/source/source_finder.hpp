//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_SOURCE_FINDER_HPP
#define SHADE_SOURCE_FINDER_HPP

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include <shared/utils/cstring.hpp>

namespace shade {
    struct compile_options;

    /// Finds the file of an import, and reads files. See /docs/compiler/source-loading.md#finding-a-file.
    class source_finder {
        private:
            std::filesystem::path p_import_folder;
            /// Empty if a program that is only a text has no such folder. The path itself is also empty for the current folder.
            std::optional<std::filesystem::path> p_project_folder;
            /// By the real path. See /docs/compiler/source-loading.md#texts-of-the-host.
            std::unordered_map<std::filesystem::path::string_type, cstring> p_open_files;

            /// The path of an import that starts with the name of a fixed folder, or the reason why it cannot be used.
            [[nodiscard]] std::expected<std::filesystem::path, std::string> replace_fixed_folder(std::string_view import_path) const;

        public:
            explicit source_finder(const compile_options &options);

            /// Used for `$project`, unless the host has chosen another folder.
            void set_main_folder(const std::filesystem::path &folder);

            /// Returns the path of the file, or the text of the error. A text that is not a file has no folder.
            [[nodiscard]] std::expected<std::filesystem::path, std::string> find(const cstring &import_path, const std::optional<std::filesystem::path> &folder_of_importing_file) const;

            /// The text that the host has for the file, or otherwise that on the disk. Empty if the file cannot be read.
            [[nodiscard]] std::optional<cstring> read(const std::filesystem::path &real_path) const;

            /// Absolute, and without symbolic links, so that each file has one path. A file that does not exist keeps the path that is given.
            static std::filesystem::path get_real_path(const std::filesystem::path &path);

            /// A path in the source and the arguments is UTF-8 on every platform.
            static std::filesystem::path get_path(std::string_view text);
            static cstring get_text(const std::filesystem::path &path);
    };
} // shade

#endif //SHADE_SOURCE_FINDER_HPP
