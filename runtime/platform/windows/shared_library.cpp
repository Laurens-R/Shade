//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../libraries/shared_library.hpp"

#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace shade {
    namespace {
        std::string get_last_error() {
            char text[512];
            const DWORD error = GetLastError();
            DWORD length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0, text, sizeof(text), nullptr);

            //the text ends with a new line
            while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r')) {
                length--;
            }

            return {text, length};
        }
    }

    shared_library::shared_library(void *handle) : p_handle(handle) {
    }

    shared_library::shared_library(shared_library &&other) noexcept : p_handle(std::exchange(other.p_handle, nullptr)) {
    }

    shared_library::~shared_library() {
        if (p_handle != nullptr) {
            FreeLibrary(static_cast<HMODULE>(p_handle));
        }
    }

    std::expected<shared_library, std::string> shared_library::load_file(const std::filesystem::path &path) {
        //also finds the libraries that this one needs in the same folder
        if (const HMODULE handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)) {
            return shared_library(handle);
        }

        return std::unexpected(get_last_error());
    }

    std::expected<shared_library, std::string> shared_library::load_name(const std::string &name) {
        const std::filesystem::path path(std::u8string(name.begin(), name.end()));

        if (const HMODULE handle = LoadLibraryW(path.c_str())) {
            return shared_library(handle);
        }

        return std::unexpected(get_last_error());
    }

    uint64_t shared_library::find_function(const std::string &name) const {
        return reinterpret_cast<uint64_t>(GetProcAddress(static_cast<HMODULE>(p_handle), name.c_str()));
    }
} // shade
