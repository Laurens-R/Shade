//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "../../command_folder.hpp"

#include <cstdint>
#include <string>
#include <system_error>

#include <mach-o/dyld.h>

namespace shade {
    std::filesystem::path command_folder::get() {
        uint32_t size = 0;
        //without enough space, only the size is written
        _NSGetExecutablePath(nullptr, &size);
        std::string path(size, '\0');

        if (_NSGetExecutablePath(path.data(), &size) != 0) {
            return {};
        }

        //the size includes the null character at the end, and possibly more of them
        std::error_code error;
        const auto real_path = std::filesystem::canonical(path.c_str(), error);

        return error ? std::filesystem::path() : real_path.parent_path();
    }
} // shade
