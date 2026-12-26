//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "temporary_folder.hpp"

#include <format>
#include <random>
#include <system_error>

namespace shade {
    temporary_folder::temporary_folder(const std::filesystem::path &parent) {
        std::random_device random;
        std::error_code error;

        //a folder that exists already belongs to someone else, and gives no error
        while (!error) {
            const auto path = parent / std::format(".shade-{:08x}{:08x}", random(), random());

            if (std::filesystem::create_directory(path, error)) {
                p_path = path;
                return;
            }
        }
    }

    temporary_folder::~temporary_folder() {
        if (!p_path.empty()) {
            std::error_code error;
            std::filesystem::remove_all(p_path, error);
        }
    }

    const std::filesystem::path &temporary_folder::get_path() const {
        return p_path;
    }
} // shade
