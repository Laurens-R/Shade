//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_OPEN_FILE_HPP
#define SHADE_OPEN_FILE_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "file_error.hpp"

namespace shade {
    /// The same values as in Shade. See /docs/runtime/standard-library/files.md#the-struct-file.
    enum class open_mode : int32_t { read, write, append, update, create };
    enum class seek_origin : int32_t { start, current, end };

    /// A file with its mode. Its destructor closes the file, and cannot report a failure. See /docs/runtime/standard-library/files.md#in-c.
    class open_file {
        private:
            enum class file_action { none, read, write };

            std::fstream p_stream;
            /// For the texts of errors.
            std::string p_path;
            open_mode p_mode;
            file_action p_last_action = file_action::none;

            explicit open_file(std::string path, open_mode mode);

            /// Call this directly after the failure.
            [[nodiscard]] std::unexpected<file_error> fail(std::string_view action) const;
            /// Forgets the previous failure, and throws if the mode does not allow this action.
            [[nodiscard]] std::expected<void, file_error> begin(file_action action);
            /// Whether reading ended because of a failure, and not at the end of the file.
            [[nodiscard]] bool has_failed_to_read() const;
            [[nodiscard]] bool can_read() const;
            [[nodiscard]] bool can_write() const;

        public:
            [[nodiscard]] static std::expected<open_file, file_error> open(std::string_view path, open_mode mode);

            /// Fills the buffer. The count is only less than its length at the end of the file or after a failure. The error is empty if it succeeded.
            [[nodiscard]] size_t read(std::span<char> buffer, std::optional<file_error> &error);
            /// Everything from the current position.
            [[nodiscard]] std::expected<std::string, file_error> read_all();
            /// Nothing at the end of the file.
            [[nodiscard]] std::expected<std::optional<std::string>, file_error> read_line();
            [[nodiscard]] std::expected<void, file_error> write(std::string_view bytes);
            [[nodiscard]] std::expected<void, file_error> seek(int64_t offset, seek_origin origin);
            [[nodiscard]] std::expected<uint64_t, file_error> get_position();
            [[nodiscard]] std::expected<uint64_t, file_error> get_size();
            [[nodiscard]] std::expected<void, file_error> flush();
            /// The file is always closed afterwards.
            [[nodiscard]] std::expected<void, file_error> close();
    };
} // shade

#endif //SHADE_OPEN_FILE_HPP
