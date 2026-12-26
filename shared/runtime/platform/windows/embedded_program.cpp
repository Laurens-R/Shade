//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "../../embedded_program.hpp"

#include <limits>
#include <string_view>
#include <system_error>

#ifndef NOMINMAX
#define NOMINMAX
#endif
//first, because `imagehlp.h` uses its types
#include <windows.h>
#include <imagehlp.h>

namespace shade {
    namespace {
        constexpr std::wstring_view resource_name = L"SHADE_BYTECODE";
        constexpr WORD no_language = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);

        /// `RT_RCDATA` has another type if the project is compiled without `UNICODE`.
        LPCWSTR get_resource_type() {
            return reinterpret_cast<LPCWSTR>(RT_RCDATA);
        }

        /// Returns whether the file can be written and has no signature anymore.
        bool remove_signatures(const std::filesystem::path &executable) {
            const HANDLE file = CreateFileW(executable.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

            if (file == INVALID_HANDLE_VALUE) {
                return false;
            }

            DWORD signature_count = 0;

            //this can also fail because there are no signatures. If it is not an executable, adding the resource fails.
            if (!ImageEnumerateCertificates(file, CERT_SECTION_TYPE_ANY, &signature_count, nullptr, 0)) {
                signature_count = 0;
            }

            bool is_removed = true;

            //the others move to the front when the first one is removed
            for (DWORD index = 0; index < signature_count && is_removed; index++) {
                is_removed = ImageRemoveCertificate(file, 0) != FALSE;
            }

            //the resource cannot be added while the file is open
            return CloseHandle(file) != FALSE && is_removed;
        }

        /// Copies the bytecode out of a file that is loaded as data.
        std::expected<std::optional<std::vector<std::byte>>, embedded_program_find_error> read_bytecode(const HMODULE loaded_file) {
            const HRSRC resource = FindResourceExW(loaded_file, get_resource_type(), resource_name.data(), no_language);

            if (resource == nullptr) {
                const DWORD error = GetLastError();
                const bool is_missing = error == ERROR_RESOURCE_DATA_NOT_FOUND
                    || error == ERROR_RESOURCE_TYPE_NOT_FOUND
                    || error == ERROR_RESOURCE_NAME_NOT_FOUND
                    || error == ERROR_RESOURCE_LANG_NOT_FOUND;

                if (is_missing) {
                    return std::nullopt;
                }

                return std::unexpected(embedded_program_find_error::bytecode_is_damaged);
            }

            const DWORD size = SizeofResource(loaded_file, resource);
            const HGLOBAL loaded_resource = LoadResource(loaded_file, resource);
            const void *const address = loaded_resource == nullptr ? nullptr : LockResource(loaded_resource);

            if (size == 0 || address == nullptr) {
                return std::unexpected(embedded_program_find_error::bytecode_is_damaged);
            }

            const auto *const bytes = static_cast<const std::byte *>(address);

            return std::vector(bytes, bytes + size);
        }
    }

    std::expected<void, embedded_program_add_error> embedded_program::add(const std::filesystem::path &executable, const std::span<const std::byte> bytecode) {
        //Windows removes a resource without contents instead of adding it
        if (bytecode.empty() || bytecode.size() > std::numeric_limits<DWORD>::max() || !remove_signatures(executable)) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_written);
        }

        const HANDLE update = BeginUpdateResourceW(executable.c_str(), FALSE);

        if (update == nullptr) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_written);
        }

        //the function does not change the bytes, although its parameter is not `const`
        const bool is_added = UpdateResourceW(update, get_resource_type(), resource_name.data(), no_language, const_cast<std::byte *>(bytecode.data()), static_cast<DWORD>(bytecode.size())) != FALSE;

        //this writes the file, or only closes it if the resource could not be added
        if (!EndUpdateResourceW(update, is_added ? FALSE : TRUE) || !is_added) {
            return std::unexpected(embedded_program_add_error::file_cannot_be_written);
        }

        return {};
    }

    std::expected<std::optional<std::vector<std::byte>>, embedded_program_find_error> embedded_program::find(const std::filesystem::path &executable) {
        //Windows would look for a path without a folder in other folders too
        std::error_code error;
        auto path = std::filesystem::absolute(executable, error);

        if (error || !std::filesystem::is_regular_file(path, error)) {
            return std::unexpected(embedded_program_find_error::file_cannot_be_read);
        }

        //without the point at the end, Windows can add `.dll` to a name without an extension
        if (!path.has_extension()) {
            path += L".";
        }

        const HMODULE loaded_file = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);

        if (loaded_file == nullptr) {
            const DWORD load_error = GetLastError();

            //the second one is for an empty file
            if (load_error == ERROR_BAD_EXE_FORMAT || load_error == ERROR_FILE_INVALID) {
                return std::nullopt;
            }

            return std::unexpected(embedded_program_find_error::file_cannot_be_read);
        }

        auto bytecode = read_bytecode(loaded_file);
        FreeLibrary(loaded_file);

        return bytecode;
    }
} // shade
