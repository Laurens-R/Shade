//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FILESYSTEM_OPERATIONS_HPP
#define SHADE_FILESYSTEM_OPERATIONS_HPP

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "date_time.hpp"
#include "file_error.hpp"

namespace shade {
    /// The same values as in Shade. See /docs/runtime/standard-library/filesystem.md#information.
    enum class file_kind : int32_t { file, folder, other };

    struct file_info {
        file_kind kind = file_kind::file;
        uint64_t size = 0;
        timestamp changed;
    };

    /// What `std::filesystem` does with the disk. An empty path is `not_found`. See /docs/runtime/standard-library/filesystem.md.
    class filesystem_operations {
        public:
            using path = std::filesystem::path;
            using result = std::expected<void, file_error>;

            /// Without a `/` at the end, which would make the operating system use what a link leads to.
            [[nodiscard]] static path remove_last_separator(path path);

            [[nodiscard]] static std::expected<path, file_error> get_absolute(const path &path);
            [[nodiscard]] static std::expected<file_info, file_error> get_info(const path &path);
            /// The texts of the paths, in the order of their bytes.
            [[nodiscard]] static std::expected<std::vector<std::string>, file_error> list(const path &folder, bool includes_subfolders);
            [[nodiscard]] static result create_folder(const path &path);
            [[nodiscard]] static result copy(const path &from, const path &to, bool replaces);
            [[nodiscard]] static result move(const path &from, const path &to, bool replaces);
            [[nodiscard]] static result remove(const path &path);
            [[nodiscard]] static result remove_all(const path &path);
    };
} // shade

#endif //SHADE_FILESYSTEM_OPERATIONS_HPP
