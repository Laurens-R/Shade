//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "library_finder.hpp"

#include <system_error>

#include <shared/platform.hpp>

namespace shade {
    std::expected<shared_library, std::string> library_finder::load(const std::string &name) const {
        const auto file_name = name + std::string(get_properties(current_platform).library_extension);

        for (const auto &folder : p_folders) {
            const auto path = folder / std::u8string(file_name.begin(), file_name.end());
            std::error_code error;

            //a file that exists but cannot be loaded is an error, because another library with the same name would be a surprise
            if (std::filesystem::exists(path, error)) {
                return shared_library::load_file(path);
            }
        }

        return shared_library::load_name(file_name);
    }

    void library_finder::add_folder(const std::filesystem::path &folder) {
        p_folders.push_back(std::filesystem::absolute(folder));
    }

    const std::expected<shared_library, std::string> &library_finder::find(const std::string &name) {
        const auto existing = p_libraries.find(name);

        if (existing != p_libraries.end()) {
            return existing->second.result;
        }

        return p_libraries.emplace(name, load(name)).first->second.result;
    }
} // shade
