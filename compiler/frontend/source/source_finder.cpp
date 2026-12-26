//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "source_finder.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <system_error>

#include "../compile_options.hpp"
#include "../lang/spelling.hpp"

namespace shade {
    namespace {
        /// A folder can have the name of a file, but is never one.
        bool is_file(const std::filesystem::path &path) {
            std::error_code error;

            return std::filesystem::exists(path, error) && !std::filesystem::is_directory(path, error);
        }
    }

    source_finder::source_finder(const compile_options &options)
        : p_import_folder(options.import_folder), p_open_files(options.open_files) {
        if (!options.project_folder.empty()) {
            p_project_folder = options.project_folder;
        }
    }

    void source_finder::set_main_folder(const std::filesystem::path &folder) {
        if (!p_project_folder) {
            p_project_folder = folder;
        }
    }

    std::expected<std::filesystem::path, std::string> source_finder::replace_fixed_folder(const std::string_view import_path) const {
        const auto name = import_path.substr(0, import_path.find('/'));
        auto path_in_folder = import_path.substr(name.length());
        //with a separator in front of it, the rest would be an absolute path
        path_in_folder.remove_prefix(std::min(path_in_folder.find_first_not_of('/'), path_in_folder.length()));

        if (name == spelling::imports::project_folder) {
            if (!p_project_folder) {
                return std::unexpected(std::format("`{}` cannot be used, because there is no project folder.", name));
            }

            return *p_project_folder / get_path(path_in_folder);
        }

        if (name == spelling::imports::lib_folder) {
            if (p_import_folder.empty()) {
                return std::unexpected(std::format("`{}` cannot be used, because there is no lib folder.", name));
            }

            return p_import_folder / get_path(path_in_folder);
        }

        return std::unexpected(std::format("`{}` is not a known folder. Use `{}` or `{}`.", name, spelling::imports::project_folder, spelling::imports::lib_folder));
    }

    std::expected<std::filesystem::path, std::string> source_finder::find(const cstring &import_path, const std::optional<std::filesystem::path> &folder_of_importing_file) const {
        auto text = import_path.to_std_string();
        std::ranges::replace(text, '\\', '/');
        const auto not_found = std::unexpected(std::format("The file `{}` cannot be found.", import_path.to_std_string_view()));

        if (text.starts_with(spelling::imports::fixed_folder_indicator)) {
            const auto path = replace_fixed_folder(text);

            return !path || is_file(*path) ? path : not_found;
        }

        //an absolute path replaces the folder in front of it
        const auto path = get_path(text);

        if (path.is_absolute()) {
            return is_file(path) ? std::expected<std::filesystem::path, std::string>(path) : not_found;
        }

        if (folder_of_importing_file && is_file(*folder_of_importing_file / path)) {
            return *folder_of_importing_file / path;
        }

        if (!p_import_folder.empty() && is_file(p_import_folder / path)) {
            return p_import_folder / path;
        }

        return not_found;
    }

    std::optional<cstring> source_finder::read(const std::filesystem::path &real_path) const {
        if (const auto open_file = p_open_files.find(real_path.native()); open_file != p_open_files.end()) {
            return open_file->second;
        }

        std::error_code error;

        //a directory can be opened on macOS, but not read
        if (std::filesystem::is_directory(real_path, error)) {
            return std::nullopt;
        }

        std::ifstream file(real_path, std::ios::binary);

        if (!file) {
            return std::nullopt;
        }

        const std::string text(std::istreambuf_iterator(file), {});

        return cstring(std::string_view(text));
    }

    std::filesystem::path source_finder::get_real_path(const std::filesystem::path &path) {
        std::error_code error;
        auto real_path = std::filesystem::canonical(path, error);

        return error ? path : real_path;
    }

    std::filesystem::path source_finder::get_path(const std::string_view text) {
        return std::u8string(text.begin(), text.end());
    }

    cstring source_finder::get_text(const std::filesystem::path &path) {
        const auto text = path.u8string();

        return cstring(std::string_view(reinterpret_cast<const char *>(text.data()), text.length()));
    }
} // shade
