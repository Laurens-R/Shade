//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "../../command_folder.hpp"

#include <string>
#include <system_error>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace shade {
    std::filesystem::path command_folder::get() {
        std::wstring path(MAX_PATH, L'\0');
        auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

        //a path that does not fit fills the complete buffer
        while (length == path.size()) {
            path.resize(path.size() * 2);
            length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        }

        path.resize(length);
        std::error_code error;
        const auto real_path = std::filesystem::canonical(path, error);

        return error ? std::filesystem::path() : real_path.parent_path();
    }
} // shade
