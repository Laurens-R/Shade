//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "open_file.hpp"

#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <format>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "error_codes.hpp"
#include "line_reader.hpp"
#include "path_text.hpp"

namespace shade {
    namespace {
        constexpr size_t smallest_buffer = 4096;

        std::ios::openmode get_stream_mode(const open_mode mode) {
            switch (mode) {
                case open_mode::read: return std::ios::binary | std::ios::in;
                case open_mode::write: return std::ios::binary | std::ios::out | std::ios::trunc;
                //without `ate`, the position is only at the end after the first write
                case open_mode::append: return std::ios::binary | std::ios::out | std::ios::app | std::ios::ate;
                case open_mode::update: return std::ios::binary | std::ios::in | std::ios::out;
                case open_mode::create: return std::ios::binary | std::ios::out | std::ios::noreplace;
            }

            //an enum of Shade can have every value, through a conversion
            throw std::invalid_argument("The mode to open a file with does not exist.");
        }
    }

    open_file::open_file(std::string path, const open_mode mode) : p_path(std::move(path)), p_mode(mode) {
    }

    std::unexpected<file_error> open_file::fail(const std::string_view action) const {
        //the C++ standard does not promise that the reason is here, but the libraries of both platforms do this
        return std::unexpected(file_error::create({errno, std::generic_category()}, "file", p_path, action));
    }

    std::expected<void, file_error> open_file::begin(const file_action action) {
        if (action == file_action::read && !can_read()) {
            throw std::logic_error("The file is not open for reading.");
        }

        if (action == file_action::write && !can_write()) {
            throw std::logic_error("The file is not open for writing.");
        }

        p_stream.clear();
        errno = 0;

        //C++ requires this between reading and writing
        if (p_last_action != file_action::none && p_last_action != action && !p_stream.seekg(0, std::ios::cur)) {
            return fail("used");
        }

        p_last_action = action;

        return {};
    }

    bool open_file::has_failed_to_read() const {
        //the C++ library of macOS reports every failure as the end of the file, and only leaves the reason
        //the library of C asks whether a device is a terminal, and leaves `ENOTTY` if it is not, which is no failure
        return p_stream.bad() || (p_stream.eof() && errno != 0 && errno != ENOTTY);
    }

    bool open_file::can_read() const {
        return p_mode == open_mode::read || p_mode == open_mode::update;
    }

    bool open_file::can_write() const {
        return p_mode != open_mode::read;
    }

    std::expected<open_file, file_error> open_file::open(const std::string_view path, const open_mode mode) {
        const auto stream_mode = get_stream_mode(mode);

        const auto system_path = path_text::to_checked_path(path);

        if (!system_path) {
            return std::unexpected(system_path.error());
        }

        open_file file(std::string(path), mode);
        std::error_code ignored;

        //macOS can open a folder as a file, and only fails while reading
        if (std::filesystem::is_directory(*system_path, ignored)) {
            return std::unexpected(file_error{error_codes::is_a_folder, std::format("The path `{}` leads to a folder.", path)});
        }

        errno = 0;
        file.p_stream.open(*system_path, stream_mode);

        if (!file.p_stream) {
            return file.fail("opened");
        }

        return file;
    }

    size_t open_file::read(const std::span<char> buffer, std::optional<file_error> &error) {
        if (auto begun = begin(file_action::read); !begun) {
            error = std::move(begun.error());

            return 0;
        }

        p_stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));

        if (has_failed_to_read()) {
            error = fail("read").error();
        }

        return static_cast<size_t>(p_stream.gcount());
    }

    std::expected<std::string, file_error> open_file::read_all() {
        std::error_code ignored;
        const auto size = std::filesystem::file_size(path_text::to_path(p_path), ignored);
        //one byte more than the size, so that the first read finds the end. What is not an ordinary file has no size.
        std::string contents(ignored ? smallest_buffer : std::max<size_t>(size + 1, smallest_buffer), '\0');
        size_t length = 0;

        while (true) {
            std::optional<file_error> error;
            length += read(std::span(contents).subspan(length), error);

            if (error) {
                return std::unexpected(std::move(*error));
            }

            if (length < contents.length()) {
                break;
            }

            //the file has become larger meanwhile, or has no size
            contents.resize(contents.length() * 2);
        }

        contents.resize(length);

        return contents;
    }

    std::expected<std::optional<std::string>, file_error> open_file::read_line() {
        if (auto begun = begin(file_action::read); !begun) {
            return std::unexpected(std::move(begun.error()));
        }

        auto line = line_reader::read(p_stream);

        if (has_failed_to_read()) {
            return fail("read");
        }

        return line;
    }

    std::expected<void, file_error> open_file::write(const std::string_view bytes) {
        if (auto begun = begin(file_action::write); !begun) {
            return begun;
        }

        if (!p_stream.write(bytes.data(), static_cast<std::streamsize>(bytes.length()))) {
            return fail("written");
        }

        return {};
    }

    std::expected<void, file_error> open_file::seek(const int64_t offset, const seek_origin origin) {
        uint64_t start = 0;

        if (origin != seek_origin::start) {
            const auto found = origin == seek_origin::current ? get_position() : get_size();

            if (!found) {
                return std::unexpected(found.error());
            }

            start = *found;
        }

        //a position fits in an i64, so this calculation fits in a u64
        const auto position = start + static_cast<uint64_t>(offset);

        if (offset < 0 && position > start) {
            return std::unexpected(file_error{error_codes::files::invalid_position, "The position is before the start of the file."});
        }

        if (position > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            return std::unexpected(file_error{error_codes::other, "The position is too large."});
        }

        p_stream.clear();
        errno = 0;
        p_last_action = file_action::none;

        if (!p_stream.seekg(static_cast<std::streamoff>(position), std::ios::beg)) {
            return fail("used");
        }

        return {};
    }

    std::expected<uint64_t, file_error> open_file::get_position() {
        p_stream.clear();
        errno = 0;
        const auto position = static_cast<std::streamoff>(p_stream.tellg());

        if (position < 0) {
            return fail("used");
        }

        return static_cast<uint64_t>(position);
    }

    std::expected<uint64_t, file_error> open_file::get_size() {
        const auto position = get_position();

        if (!position) {
            return position;
        }

        p_last_action = file_action::none;

        //this also writes what is waiting
        if (!p_stream.seekg(0, std::ios::end)) {
            return fail("used");
        }

        const auto size = get_position();

        if (!p_stream.seekg(static_cast<std::streamoff>(*position), std::ios::beg)) {
            return fail("used");
        }

        return size;
    }

    std::expected<void, file_error> open_file::flush() {
        if (!can_write()) {
            return {};
        }

        p_stream.clear();
        errno = 0;

        if (!p_stream.flush()) {
            return fail("written");
        }

        return {};
    }

    std::expected<void, file_error> open_file::close() {
        p_stream.clear();
        errno = 0;
        p_stream.close();

        if (!p_stream) {
            return fail("written");
        }

        return {};
    }
} // shade
